#include "image/image_decoder.h"

#include "core/error.h"

#include <opencv2/core.hpp>
#include <opencv2/imgcodecs.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <limits>
#include <span>
#include <string>
#include <vector>

namespace pp {
namespace {

constexpr uint32_t kMaxReasonableDimension = 1'000'000;

[[nodiscard]] uint16_t read_be16(std::span<const uint8_t> data, size_t offset) {
    return static_cast<uint16_t>((static_cast<uint16_t>(data[offset]) << 8U) |
                                 static_cast<uint16_t>(data[offset + 1]));
}

[[nodiscard]] uint32_t read_be32(std::span<const uint8_t> data, size_t offset) {
    return (static_cast<uint32_t>(data[offset]) << 24U) |
           (static_cast<uint32_t>(data[offset + 1]) << 16U) |
           (static_cast<uint32_t>(data[offset + 2]) << 8U) |
           static_cast<uint32_t>(data[offset + 3]);
}

[[nodiscard]] uint16_t read_le16(std::span<const uint8_t> data, size_t offset) {
    return static_cast<uint16_t>(static_cast<uint16_t>(data[offset]) |
                                 (static_cast<uint16_t>(data[offset + 1]) << 8U));
}

[[nodiscard]] uint32_t read_le32(std::span<const uint8_t> data, size_t offset) {
    return static_cast<uint32_t>(data[offset]) |
           (static_cast<uint32_t>(data[offset + 1]) << 8U) |
           (static_cast<uint32_t>(data[offset + 2]) << 16U) |
           (static_cast<uint32_t>(data[offset + 3]) << 24U);
}

[[nodiscard]] uint16_t read_u16(std::span<const uint8_t> data, size_t offset,
                                bool little_endian) {
    return little_endian ? read_le16(data, offset) : read_be16(data, offset);
}

[[nodiscard]] uint32_t read_u32(std::span<const uint8_t> data, size_t offset,
                                bool little_endian) {
    return little_endian ? read_le32(data, offset) : read_be32(data, offset);
}

[[nodiscard]] std::string dimension_message(const char* what, uint64_t value) {
    return std::string(what) + ": " + std::to_string(value);
}

[[nodiscard]] std::vector<uint8_t> read_file(const std::filesystem::path& path,
                                             const ImageLimits& limits) {
    std::error_code error;
    const uint64_t file_size = std::filesystem::file_size(path, error);
    if (error) {
        throw CoreError(PP_ERR_DECODE_FAILED,
                        "cannot read file size: " + error.message());
    }
    if (file_size == 0) {
        throw CoreError(PP_ERR_DECODE_FAILED, "file is empty");
    }
    if (file_size > limits.max_file_bytes) {
        throw CoreError(PP_ERR_LIMIT_EXCEEDED,
                        dimension_message("file bytes", file_size));
    }

    std::ifstream stream(path, std::ios::binary);
    if (!stream) {
        throw CoreError(PP_ERR_DECODE_FAILED, "cannot open file");
    }

    std::vector<uint8_t> bytes(static_cast<size_t>(file_size));
    stream.read(reinterpret_cast<char*>(bytes.data()),
                static_cast<std::streamsize>(bytes.size()));
    if (!stream) {
        throw CoreError(PP_ERR_DECODE_FAILED, "short read while loading file");
    }
    return bytes;
}

[[nodiscard]] ImageHeader parse_png(std::span<const uint8_t> data) {
    constexpr uint8_t kSignature[8] = {0x89, 0x50, 0x4E, 0x47,
                                       0x0D, 0x0A, 0x1A, 0x0A};
    if (data.size() < 33 || std::memcmp(data.data(), kSignature, 8) != 0) {
        throw CoreError(PP_ERR_DECODE_FAILED, "invalid PNG signature");
    }

    size_t offset = 8;
    ImageHeader header;
    header.format = "png";
    bool saw_ihdr = false;
    bool has_transparency = false;

    while (offset + 12 <= data.size()) {
        const uint32_t length = read_be32(data, offset);
        const uint64_t next = static_cast<uint64_t>(offset) + 12ULL + length;
        if (next > data.size()) {
            throw CoreError(PP_ERR_DECODE_FAILED, "truncated PNG chunk");
        }

        const std::string type(reinterpret_cast<const char*>(data.data() + offset + 4), 4);
        if (type == "IHDR") {
            if (length < 13) {
                throw CoreError(PP_ERR_DECODE_FAILED, "short PNG IHDR");
            }
            header.width = read_be32(data, offset + 8);
            header.height = read_be32(data, offset + 12);
            const uint8_t bit_depth = data[offset + 16];
            const uint8_t color_type = data[offset + 17];

            switch (color_type) {
                case 0:
                    header.channels = 1;
                    break;
                case 2:
                    header.channels = 3;
                    break;
                case 3:
                    header.channels = 3;
                    break;
                case 4:
                    header.channels = 2;
                    header.has_alpha = true;
                    break;
                case 6:
                    header.channels = 4;
                    header.has_alpha = true;
                    break;
                default:
                    throw CoreError(PP_ERR_DECODE_FAILED, "unsupported PNG color type");
            }

            // OpenCV expands 1/2/4-bit and palette PNGs to 8-bit.
            header.bit_depth = (color_type == 3 || bit_depth < 8) ? 8U : bit_depth;
            saw_ihdr = true;
        } else if (type == "tRNS") {
            has_transparency = true;
        } else if (type == "IDAT" || type == "IEND") {
            break;
        }

        offset = static_cast<size_t>(next);
    }

    if (!saw_ihdr) {
        throw CoreError(PP_ERR_DECODE_FAILED, "PNG has no IHDR chunk");
    }
    if (has_transparency) {
        header.has_alpha = true;
    }
    return header;
}

[[nodiscard]] bool is_jpeg_sof(uint8_t marker) {
    switch (marker) {
        case 0xC0:
        case 0xC1:
        case 0xC2:
        case 0xC3:
        case 0xC5:
        case 0xC6:
        case 0xC7:
        case 0xC9:
        case 0xCA:
        case 0xCB:
        case 0xCD:
        case 0xCE:
        case 0xCF:
            return true;
        default:
            return false;
    }
}

[[nodiscard]] ImageHeader parse_jpeg(std::span<const uint8_t> data) {
    if (data.size() < 4 || data[0] != 0xFF || data[1] != 0xD8) {
        throw CoreError(PP_ERR_DECODE_FAILED, "invalid JPEG signature");
    }

    size_t offset = 2;
    while (offset + 2 <= data.size()) {
        if (data[offset] != 0xFF) {
            ++offset;
            continue;
        }
        while (offset < data.size() && data[offset] == 0xFF) {
            ++offset;
        }
        if (offset >= data.size()) {
            break;
        }

        const uint8_t marker = data[offset++];
        if (marker == 0xD8 || marker == 0x01 ||
            (marker >= 0xD0 && marker <= 0xD7)) {
            continue;
        }
        if (marker == 0xD9 || marker == 0xDA) {
            break;
        }
        if (offset + 2 > data.size()) {
            break;
        }

        const uint16_t length = read_be16(data, offset);
        if (length < 2 || offset + length > data.size()) {
            break;
        }
        if (is_jpeg_sof(marker)) {
            if (length < 8) {
                throw CoreError(PP_ERR_DECODE_FAILED, "short JPEG SOF segment");
            }
            ImageHeader header;
            header.format = "jpeg";
            header.bit_depth = data[offset + 2];
            header.height = read_be16(data, offset + 3);
            header.width = read_be16(data, offset + 5);
            header.channels = data[offset + 7];
            header.has_alpha = false;
            return header;
        }
        offset += length;
    }

    throw CoreError(PP_ERR_DECODE_FAILED, "JPEG has no SOF segment");
}

[[nodiscard]] uint32_t tiff_value_u32(std::span<const uint8_t> data,
                                      bool little_endian, size_t entry_offset,
                                      uint16_t type, uint32_t count) {
    const size_t value_offset = entry_offset + 8;
    if (type == 3) {  // SHORT
        if (count == 1) {
            return read_u16(data, value_offset, little_endian);
        }
        const uint32_t pointer = read_u32(data, value_offset, little_endian);
        if (static_cast<uint64_t>(pointer) + 2ULL > data.size()) {
            throw CoreError(PP_ERR_DECODE_FAILED, "TIFF tag points outside file");
        }
        return read_u16(data, pointer, little_endian);
    }
    if (type == 4) {  // LONG
        if (count == 1) {
            return read_u32(data, value_offset, little_endian);
        }
        const uint32_t pointer = read_u32(data, value_offset, little_endian);
        if (static_cast<uint64_t>(pointer) + 4ULL > data.size()) {
            throw CoreError(PP_ERR_DECODE_FAILED, "TIFF tag points outside file");
        }
        return read_u32(data, pointer, little_endian);
    }
    throw CoreError(PP_ERR_DECODE_FAILED, "unsupported TIFF tag type");
}

[[nodiscard]] ImageHeader parse_tiff(std::span<const uint8_t> data) {
    if (data.size() < 8) {
        throw CoreError(PP_ERR_DECODE_FAILED, "truncated TIFF header");
    }

    bool little_endian = false;
    if (data[0] == 'I' && data[1] == 'I') {
        little_endian = true;
    } else if (!(data[0] == 'M' && data[1] == 'M')) {
        throw CoreError(PP_ERR_DECODE_FAILED, "invalid TIFF byte order");
    }
    if (read_u16(data, 2, little_endian) != 42) {
        throw CoreError(PP_ERR_DECODE_FAILED, "invalid TIFF magic");
    }

    const uint32_t ifd = read_u32(data, 4, little_endian);
    if (static_cast<uint64_t>(ifd) + 2ULL > data.size()) {
        throw CoreError(PP_ERR_DECODE_FAILED, "TIFF IFD outside file");
    }

    const uint16_t entry_count = read_u16(data, ifd, little_endian);
    if (static_cast<uint64_t>(ifd) + 2ULL +
            static_cast<uint64_t>(entry_count) * 12ULL >
        data.size()) {
        throw CoreError(PP_ERR_DECODE_FAILED, "truncated TIFF IFD");
    }

    ImageHeader header;
    header.format = "tiff";
    header.channels = 1;
    header.bit_depth = 1;

    for (uint16_t index = 0; index < entry_count; ++index) {
        const size_t entry = static_cast<size_t>(ifd) + 2ULL +
                             static_cast<size_t>(index) * 12ULL;
        const uint16_t tag = read_u16(data, entry, little_endian);
        const uint16_t type = read_u16(data, entry + 2, little_endian);
        const uint32_t count = read_u32(data, entry + 4, little_endian);

        switch (tag) {
            case 256:  // ImageWidth
                header.width = tiff_value_u32(data, little_endian, entry, type, count);
                break;
            case 257:  // ImageLength
                header.height = tiff_value_u32(data, little_endian, entry, type, count);
                break;
            case 258:  // BitsPerSample
                header.bit_depth = tiff_value_u32(data, little_endian, entry, type, count);
                break;
            case 277:  // SamplesPerPixel
                header.channels = tiff_value_u32(data, little_endian, entry, type, count);
                break;
            case 338:  // ExtraSamples
                header.has_alpha = true;
                break;
            default:
                break;
        }
    }

    if (header.bit_depth < 8) {
        header.bit_depth = 8;
    }
    if (header.channels >= 4) {
        header.has_alpha = true;
    }
    return header;
}

[[nodiscard]] ImageHeader parse_bmp(std::span<const uint8_t> data) {
    if (data.size() < 26 || data[0] != 'B' || data[1] != 'M') {
        throw CoreError(PP_ERR_DECODE_FAILED, "invalid BMP signature");
    }

    const uint32_t dib_size = read_le32(data, 14);
    ImageHeader header;
    header.format = "bmp";
    header.bit_depth = 8;
    header.has_alpha = false;

    if (dib_size == 12) {
        header.width = read_le16(data, 18);
        header.height = read_le16(data, 20);
        header.channels = 3;
        return header;
    }
    if (dib_size < 40 || data.size() < 30) {
        throw CoreError(PP_ERR_DECODE_FAILED, "unsupported BMP DIB header");
    }

    const int32_t width = static_cast<int32_t>(read_le32(data, 18));
    const int32_t height = static_cast<int32_t>(read_le32(data, 22));
    const uint16_t bit_count = read_le16(data, 28);

    header.width = static_cast<uint32_t>(width < 0 ? -width : width);
    header.height = static_cast<uint32_t>(height < 0 ? -height : height);
    header.channels = bit_count == 32 ? 4 : 3;
    // OpenCV normalizes BMP to 8-bit BGR(A); alpha in BMPs is usually unused.
    header.bit_depth = 8;
    return header;
}

void validate_header(const ImageHeader& header, const ImageLimits& limits,
                     uint64_t max_decoded_bytes) {
    if (header.width == 0 || header.height == 0) {
        throw CoreError(PP_ERR_DECODE_FAILED, "image has zero dimensions");
    }
    if (header.width < limits.min_dimension ||
        header.height < limits.min_dimension) {
        throw CoreError(PP_ERR_LIMIT_EXCEEDED,
                        dimension_message("dimension below minimum", header.width));
    }
    if (header.width > limits.max_dimension ||
        header.height > limits.max_dimension ||
        header.width > kMaxReasonableDimension ||
        header.height > kMaxReasonableDimension) {
        throw CoreError(PP_ERR_LIMIT_EXCEEDED,
                        dimension_message("dimension above maximum", header.width));
    }

    const uint64_t pixels = static_cast<uint64_t>(header.width) *
                            static_cast<uint64_t>(header.height);
    if (pixels > limits.max_pixels) {
        throw CoreError(PP_ERR_LIMIT_EXCEEDED,
                        dimension_message("pixel count", pixels));
    }
    if (header.bit_depth != 8 && header.bit_depth != 16) {
        throw CoreError(PP_ERR_DECODE_FAILED, "unsupported bit depth");
    }

    const uint64_t decoded_bytes = pixels * 4ULL * (header.bit_depth / 8ULL);
    if (max_decoded_bytes > 0 && decoded_bytes > max_decoded_bytes) {
        throw CoreError(PP_ERR_LIMIT_EXCEEDED,
                        dimension_message("decoded bytes", decoded_bytes));
    }
}

[[nodiscard]] ImageHeader parse_header(std::span<const uint8_t> data) {
    if (data.size() >= 8) {
        constexpr uint8_t kPngSignature[8] = {0x89, 0x50, 0x4E, 0x47,
                                              0x0D, 0x0A, 0x1A, 0x0A};
        if (std::memcmp(data.data(), kPngSignature, 8) == 0) {
            return parse_png(data);
        }
        if (data[0] == 'I' && data[1] == 'I' && data[2] == 0x2A && data[3] == 0x00) {
            return parse_tiff(data);
        }
        if (data[0] == 'M' && data[1] == 'M' && data[2] == 0x00 && data[3] == 0x2A) {
            return parse_tiff(data);
        }
    }
    if (data.size() >= 2 && data[0] == 0xFF && data[1] == 0xD8) {
        return parse_jpeg(data);
    }
    if (data.size() >= 2 && data[0] == 'B' && data[1] == 'M') {
        return parse_bmp(data);
    }
    throw CoreError(PP_ERR_DECODE_FAILED, "unsupported image format");
}

template <typename T>
void convert_to_rgba(const cv::Mat& source, ImageBuffer& output,
                     bool ignore_alpha) {
    constexpr T kMax = std::numeric_limits<T>::max();
    const int channels = source.channels();
    const size_t row_bytes = static_cast<size_t>(output.stride_bytes());

    for (int y = 0; y < source.rows; ++y) {
        const T* src = source.ptr<T>(y);
        T* dst = reinterpret_cast<T*>(output.pixels.data() +
                                       static_cast<size_t>(y) * row_bytes);
        for (int x = 0; x < source.cols; ++x) {
            T red = kMax;
            T green = kMax;
            T blue = kMax;
            T alpha = kMax;

            if (channels == 1) {
                green = src[0];
                red = green;
                blue = green;
            } else if (channels == 2) {
                green = src[0];
                red = green;
                blue = green;
                alpha = src[1];
            } else if (channels == 3) {
                blue = src[0];
                green = src[1];
                red = src[2];
            } else {
                blue = src[0];
                green = src[1];
                red = src[2];
                alpha = ignore_alpha ? kMax : src[3];
            }

            dst[0] = red;
            dst[1] = green;
            dst[2] = blue;
            dst[3] = alpha;
            src += channels;
            dst += 4;
        }
    }
}

[[nodiscard]] ImageBuffer decode_pixels(std::span<const uint8_t> data,
                                        const ImageHeader& header) {
    const int flags = cv::IMREAD_UNCHANGED | cv::IMREAD_IGNORE_ORIENTATION;
    const cv::Mat source =
        cv::imdecode(cv::Mat(1, static_cast<int>(data.size()), CV_8UC1,
                             const_cast<uint8_t*>(data.data())),
                     flags);
    if (source.empty()) {
        throw CoreError(PP_ERR_DECODE_FAILED, "OpenCV could not decode the image");
    }
    if (source.cols != static_cast<int>(header.width) ||
        source.rows != static_cast<int>(header.height)) {
        throw CoreError(PP_ERR_DECODE_FAILED,
                        "decoded dimensions do not match the header");
    }
    if (source.depth() != CV_8U && source.depth() != CV_16U) {
        throw CoreError(PP_ERR_DECODE_FAILED, "unsupported decoded pixel depth");
    }
    if (source.channels() < 1 || source.channels() > 4) {
        throw CoreError(PP_ERR_DECODE_FAILED, "unsupported decoded channel count");
    }

    ImageBuffer output;
    output.width = static_cast<uint32_t>(source.cols);
    output.height = static_cast<uint32_t>(source.rows);
    output.source_channels = header.channels;
    output.has_alpha = header.has_alpha;
    output.bit_depth = source.depth() == CV_16U ? 16U : 8U;
    output.format =
        output.bit_depth == 16 ? ImageFormat::rgba16 : ImageFormat::rgba8;

    const size_t byte_count =
        static_cast<size_t>(output.width) * static_cast<size_t>(output.height) *
        4U * (output.bit_depth / 8U);
    output.pixels.resize(byte_count);

    const bool ignore_alpha = header.format == "bmp";
    if (output.bit_depth == 16) {
        convert_to_rgba<uint16_t>(source, output, ignore_alpha);
    } else {
        convert_to_rgba<uint8_t>(source, output, ignore_alpha);
    }
    return output;
}

}  // namespace

ImageHeader ImageDecoder::read_header(const std::filesystem::path& path,
                                      const ImageLimits& limits) {
    const std::vector<uint8_t> bytes = read_file(path, limits);
    ImageHeader header = parse_header(bytes);
    validate_header(header, limits, 0);
    return header;
}

ImageBuffer ImageDecoder::decode(const std::filesystem::path& path,
                                 const ImageLimits& limits,
                                 uint64_t max_decoded_bytes) {
    const std::vector<uint8_t> bytes = read_file(path, limits);
    const ImageHeader header = parse_header(bytes);
    validate_header(header, limits, max_decoded_bytes);
    return decode_pixels(bytes, header);
}

}  // namespace pp
