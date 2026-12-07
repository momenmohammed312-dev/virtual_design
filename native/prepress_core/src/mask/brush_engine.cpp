#include "mask/brush_engine.h"

#include "core/error.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <set>
#include <utility>
#include <vector>

namespace pp {
namespace {

constexpr size_t kTileBytes =
    static_cast<size_t>(kMaskTileSize) * kMaskTileSize;

struct Segment {
    double x0 = 0.0;
    double y0 = 0.0;
    double x1 = 0.0;
    double y1 = 0.0;
};

[[nodiscard]] bool is_finite(float value) noexcept {
    return std::isfinite(static_cast<double>(value));
}

[[nodiscard]] std::vector<Segment> make_segments(
    std::span<const float> points) {
    std::vector<Segment> segments;
    if (points.size() == 2) {
        segments.push_back(
            Segment{points[0], points[1], points[0], points[1]});
        return segments;
    }
    segments.reserve(points.size() / 2 - 1);
    for (size_t i = 2; i < points.size(); i += 2) {
        segments.push_back(Segment{points[i - 2], points[i - 1], points[i],
                                   points[i + 1]});
    }
    return segments;
}

[[nodiscard]] double squared_distance_to_segment(const Segment& segment,
                                                 double x, double y) noexcept {
    const double dx = segment.x1 - segment.x0;
    const double dy = segment.y1 - segment.y0;
    const double length_squared = dx * dx + dy * dy;
    if (length_squared <= 0.0) {
        const double px = x - segment.x0;
        const double py = y - segment.y0;
        return px * px + py * py;
    }
    const double t = std::clamp(
        ((x - segment.x0) * dx + (y - segment.y0) * dy) / length_squared, 0.0,
        1.0);
    const double px = x - (segment.x0 + t * dx);
    const double py = y - (segment.y0 + t * dy);
    return px * px + py * py;
}

}  // namespace

std::vector<TileChange> BrushEngine::apply_stroke(
    DeltaMaskLayer& layer, std::span<const float> xy_points, float radius,
    BrushMode mode) {
    if (xy_points.empty() || xy_points.size() % 2 != 0) {
        throw CoreError(PP_ERR_INVALID_ARG,
                        "BrushEngine: points must be non-empty (x, y) pairs");
    }
    if (!is_finite(radius) || radius <= 0.0F) {
        throw CoreError(PP_ERR_INVALID_ARG,
                        "BrushEngine: radius must be finite and positive");
    }
    for (const float value : xy_points) {
        if (!is_finite(value)) {
            throw CoreError(PP_ERR_INVALID_ARG,
                            "BrushEngine: points must be finite");
        }
    }
    if (mode != BrushMode::paint && mode != BrushMode::erase) {
        throw CoreError(PP_ERR_INVALID_ARG,
                        "BrushEngine: unsupported brush mode");
    }

    const uint8_t value = mode == BrushMode::paint ? 255 : 0;
    const double radius_squared =
        static_cast<double>(radius) * static_cast<double>(radius);
    const std::vector<Segment> segments = make_segments(xy_points);

    // 1. Collect every tile the stroke can touch.
    std::set<uint64_t> affected;
    for (const Segment& segment : segments) {
        const double min_x = std::min(segment.x0, segment.x1) - radius;
        const double max_x = std::max(segment.x0, segment.x1) + radius;
        const double min_y = std::min(segment.y0, segment.y1) - radius;
        const double max_y = std::max(segment.y0, segment.y1) + radius;

        const double clamped_min_x = std::clamp(
            min_x, 0.0, static_cast<double>(layer.width() - 1));
        const double clamped_max_x = std::clamp(
            max_x, 0.0, static_cast<double>(layer.width() - 1));
        const double clamped_min_y = std::clamp(
            min_y, 0.0, static_cast<double>(layer.height() - 1));
        const double clamped_max_y = std::clamp(
            max_y, 0.0, static_cast<double>(layer.height() - 1));
        if (clamped_min_x > clamped_max_x || clamped_min_y > clamped_max_y) {
            continue;
        }

        const auto tile_x0 = static_cast<uint32_t>(clamped_min_x) /
                             kMaskTileSize;
        const auto tile_x1 = static_cast<uint32_t>(clamped_max_x) /
                             kMaskTileSize;
        const auto tile_y0 = static_cast<uint32_t>(clamped_min_y) /
                             kMaskTileSize;
        const auto tile_y1 = static_cast<uint32_t>(clamped_max_y) /
                             kMaskTileSize;
        for (uint32_t tile_y = tile_y0; tile_y <= tile_y1; ++tile_y) {
            for (uint32_t tile_x = tile_x0; tile_x <= tile_x1; ++tile_x) {
                affected.insert(DeltaMaskLayer::make_tile_id(tile_x, tile_y));
            }
        }
    }

    // 2. Copy each affected tile once, then rasterise all segments into it.
    std::map<uint64_t, std::vector<uint8_t>> working;
    for (const uint64_t tile : affected) {
        working.emplace(tile, layer.tile_copy(tile));
    }

    for (const Segment& segment : segments) {
        const double min_x = std::min(segment.x0, segment.x1) - radius;
        const double max_x = std::max(segment.x0, segment.x1) + radius;
        const double min_y = std::min(segment.y0, segment.y1) - radius;
        const double max_y = std::max(segment.y0, segment.y1) + radius;

        const int64_t x_start = std::max<int64_t>(
            0, static_cast<int64_t>(std::floor(min_x)));
        const int64_t x_end = std::min<int64_t>(
            static_cast<int64_t>(layer.width()) - 1,
            static_cast<int64_t>(std::ceil(max_x)));
        const int64_t y_start = std::max<int64_t>(
            0, static_cast<int64_t>(std::floor(min_y)));
        const int64_t y_end = std::min<int64_t>(
            static_cast<int64_t>(layer.height()) - 1,
            static_cast<int64_t>(std::ceil(max_y)));
        if (x_start > x_end || y_start > y_end) {
            continue;
        }

        for (int64_t y = y_start; y <= y_end; ++y) {
            for (int64_t x = x_start; x <= x_end; ++x) {
                const double pixel_x = static_cast<double>(x) + 0.5;
                const double pixel_y = static_cast<double>(y) + 0.5;
                if (squared_distance_to_segment(segment, pixel_x, pixel_y) >
                    radius_squared) {
                    continue;
                }
                const uint64_t tile = DeltaMaskLayer::make_tile_id(
                    static_cast<uint32_t>(x) / kMaskTileSize,
                    static_cast<uint32_t>(y) / kMaskTileSize);
                std::vector<uint8_t>& bytes = working.at(tile);
                const size_t offset =
                    static_cast<size_t>(y % kMaskTileSize) * kMaskTileSize +
                    static_cast<size_t>(x % kMaskTileSize);
                bytes[offset] = value;
            }
        }
    }

    // 3. Store changed tiles and return before/after diffs for undo.
    std::vector<TileChange> changes;
    for (const auto& [tile, bytes] : working) {
        if (bytes.size() != kTileBytes) {
            throw CoreError(PP_ERR_INTERNAL,
                            "BrushEngine: working tile has a wrong size");
        }
        const bool had_before = layer.has_tile(tile);
        const std::vector<uint8_t> before =
            had_before ? layer.tile_copy(tile) : std::vector<uint8_t>{};

        if (layer.matches_base(tile, bytes)) {
            if (!had_before) {
                continue;
            }
            TileChange change;
            change.tile_id = tile;
            change.had_before = true;
            change.before = before;
            change.has_after = false;
            layer.erase_tile(tile);
            changes.push_back(std::move(change));
            continue;
        }

        if (had_before && before == bytes) {
            continue;
        }

        TileChange change;
        change.tile_id = tile;
        change.had_before = had_before;
        if (had_before) {
            change.before = before;
        }
        change.has_after = true;
        change.after = bytes;
        layer.set_tile(tile, bytes);
        changes.push_back(std::move(change));
    }
    return changes;
}

}  // namespace pp
