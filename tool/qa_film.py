#!/usr/bin/env python3
"""QA gate for exported film PDFs (dev-only, not shipped in the product).

Renders each page at a fixed DPI and measures, from the rendered pixels:
  * ink bounding box per page (mm) and the union width across pages,
  * registration drift: margin strips (left of the artwork, below the
    header band, and the bottom strip) must be pixel-identical across
    pages, because every film page carries the same marks,
  * optional expectation checks: page count and union ink width.

Exit code 0 = all requested checks passed, 1 = a check failed.
Requires PyMuPDF (dev environment only; the product never calls this).
"""
import argparse
import sys

import pymupdf


def page_ink_bbox(samples: bytes, width: int, height: int, inset: int = 0):
    """Ink bbox restricted to the printable rect (margin excluded, so
    registration marks in the margin do not pollute the measurement)."""
    min_x, min_y = width, height
    max_x = max_y = -1
    x0, x1 = inset, width - inset
    y0, y1 = inset, height - inset
    for y in range(y0, y1):
        row = samples[y * width + x0:y * width + x1]
        for offset, value in enumerate(row):
            if value < 128:
                x = x0 + offset
                if x < min_x:
                    min_x = x
                if x > max_x:
                    max_x = x
                if y < min_y:
                    min_y = y
                if y > max_y:
                    max_y = y
    if max_x < 0:
        return None
    return min_x, min_y, max_x, max_y


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("pdf", help="film PDF to inspect")
    parser.add_argument("--dpi", type=int, default=300)
    parser.add_argument("--margin-mm", type=float, default=10.0)
    parser.add_argument("--expect-pages", type=int, default=0)
    parser.add_argument("--expect-width-mm", type=float, default=0.0)
    parser.add_argument("--expect-height-mm", type=float, default=0.0)
    parser.add_argument("--tolerance-mm", type=float, default=0.0,
                        help="0 = auto max(0.05mm, one device pixel)")
    args = parser.parse_args()

    doc = pymupdf.open(args.pdf)
    zoom = args.dpi / 72.0
    mm_per_px = 25.4 / args.dpi
    margin_px = int(round(args.margin_mm / mm_per_px))
    tolerance = args.tolerance_mm or max(0.05, mm_per_px)

    failures = []
    union_min_x = None
    union_max_x = None
    union_min_y = None
    union_max_y = None
    first_left_strip = None
    first_bottom_strip = None

    print(f"pages: {len(doc)}  render dpi: {args.dpi}")
    if args.expect_pages and len(doc) != args.expect_pages:
        failures.append(
            f"page count {len(doc)} != expected {args.expect_pages}")

    for index, page in enumerate(doc):
        pix = page.get_pixmap(matrix=pymupdf.Matrix(zoom, zoom),
                              colorspace=pymupdf.csGRAY, alpha=False)
        width, height, samples = pix.width, pix.height, pix.samples
        bbox = page_ink_bbox(samples, width, height, inset=margin_px)
        if bbox is None:
            print(f"page {index + 1}: NO INK")
            failures.append(f"page {index + 1} has no ink")
            continue
        min_x, min_y, max_x, max_y = bbox
        w_mm = (max_x - min_x + 1) * mm_per_px
        h_mm = (max_y - min_y + 1) * mm_per_px
        print(f"page {index + 1}: ink {w_mm:.2f} x {h_mm:.2f} mm "
              f"(bbox px x[{min_x}..{max_x}] y[{min_y}..{max_y}] "
              f"of {width}x{height})")
        union_min_x = min_x if union_min_x is None else min(union_min_x, min_x)
        union_max_x = max_x if union_max_x is None else max(union_max_x, max_x)
        union_min_y = min_y if union_min_y is None else min(union_min_y, min_y)
        union_max_y = max_y if union_max_y is None else max(union_max_y, max_y)

        # Drift strips: left margin below the header band, full bottom strip.
        header_band = margin_px
        left = bytearray()
        for y in range(header_band, height):
            left += samples[y * width:y * width + margin_px]
        bottom = samples[(height - margin_px) * width:]
        if index == 0:
            first_left_strip, first_bottom_strip = bytes(left), bottom
        else:
            if bytes(left) != first_left_strip:
                diff = sum(a != b for a, b in zip(left, first_left_strip))
                failures.append(
                    f"page {index + 1}: left-margin drift {diff} px differ")
            if bottom != first_bottom_strip:
                diff = sum(a != b for a, b in zip(bottom, first_bottom_strip))
                failures.append(
                    f"page {index + 1}: bottom-margin drift {diff} px differ")

    if union_min_x is not None:
        union_w_mm = (union_max_x - union_min_x + 1) * mm_per_px
        print(f"union ink width: {union_w_mm:.2f} mm")
        if args.expect_width_mm > 0:
            error = abs(union_w_mm - args.expect_width_mm)
            status = "PASS" if error <= tolerance else "FAIL"
            print(f"target {args.expect_width_mm:.2f} mm: error "
                  f"{error:.3f} mm (tol {tolerance:.3f}) -> {status}")
            if status == "FAIL":
                failures.append(
                    f"union width {union_w_mm:.2f} mm outside tolerance "
                    f"of target {args.expect_width_mm:.2f} mm")
        union_h_mm = (union_max_y - union_min_y + 1) * mm_per_px
        print(f"union ink height: {union_h_mm:.2f} mm")
        if args.expect_height_mm > 0:
            error = abs(union_h_mm - args.expect_height_mm)
            status = "PASS" if error <= tolerance else "FAIL"
            print(f"target {args.expect_height_mm:.2f} mm: error "
                  f"{error:.3f} mm (tol {tolerance:.3f}) -> {status}")
            if status == "FAIL":
                failures.append(
                    f"union height {union_h_mm:.2f} mm outside tolerance "
                    f"of target {args.expect_height_mm:.2f} mm")

    if failures:
        print("QA FAILED:")
        for failure in failures:
            print(" -", failure)
        return 1
    print("QA PASSED")
    return 0


if __name__ == "__main__":
    sys.exit(main())
