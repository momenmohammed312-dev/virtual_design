/*
 * W5 mask-editing tests.
 *
 * Covers the canonical Ink=255 mask store, sparse 256x256 delta tiles, brush
 * and eraser rasterisation, tile-memory release, and tile-diff undo/redo.
 */

#include "core/error.h"
#include "mask/brush_engine.h"
#include "mask/delta_mask_layer.h"
#include "mask/plate_store.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <limits>
#include <utility>
#include <vector>

namespace {

int g_failures = 0;

void check(bool condition, const char* label) {
    if (condition) {
        std::printf("[PASS] %s\n", label);
    } else {
        std::printf("[FAIL] %s\n", label);
        ++g_failures;
    }
}

std::vector<uint8_t> filled(uint32_t width, uint32_t height, uint8_t value) {
    return std::vector<uint8_t>(
        static_cast<size_t>(width) * static_cast<size_t>(height), value);
}

size_t count_value(const std::vector<uint8_t>& mask, uint8_t value) {
    return static_cast<size_t>(
        std::count(mask.begin(), mask.end(), value));
}

size_t count_disc(uint32_t width, uint32_t height, double center_x,
                  double center_y, double radius) {
    size_t count = 0;
    const double radius_squared = radius * radius;
    for (uint32_t y = 0; y < height; ++y) {
        for (uint32_t x = 0; x < width; ++x) {
            const double dx = static_cast<double>(x) + 0.5 - center_x;
            const double dy = static_cast<double>(y) + 0.5 - center_y;
            if (dx * dx + dy * dy <= radius_squared) {
                ++count;
            }
        }
    }
    return count;
}

void test_base_and_validation() {
    pp::PlateStore store(512, 512);
    const size_t plate = store.add_plate(filled(512, 512, 0));
    check(plate == 0 && store.plate_count() == 1, "first plate id is zero");
    check(store.value_at(plate, 10, 10) == 0, "empty base reads as 0");
    check(store.dirty_tile_count(plate) == 0, "fresh plate has no dirty tiles");
    check(store.composite(plate) == filled(512, 512, 0),
          "composite equals the base when there are no edits");

    bool threw = false;
    try {
        (void)store.add_plate(filled(256, 256, 0));
    } catch (const pp::CoreError& error) {
        threw = error.status() == PP_ERR_INVALID_ARG;
    }
    check(threw, "mismatched base mask size is rejected");

    threw = false;
    try {
        std::vector<uint8_t> bad = filled(512, 512, 0);
        bad[0] = 128;
        (void)store.add_plate(std::move(bad));
    } catch (const pp::CoreError& error) {
        threw = error.status() == PP_ERR_INVALID_ARG;
    }
    check(threw, "non-canonical mask values are rejected");

    threw = false;
    try {
        (void)store.value_at(99, 0, 0);
    } catch (const pp::CoreError& error) {
        threw = error.status() == PP_ERR_INVALID_ARG;
    }
    check(threw, "out-of-range plate id is rejected");

    threw = false;
    try {
        pp::PlateStore zero(0, 10);
    } catch (const pp::CoreError& error) {
        threw = error.status() == PP_ERR_INVALID_ARG;
    }
    check(threw, "zero-sized plate store is rejected");

    threw = false;
    try {
        pp::PlateStore no_undo(16, 16, 0);
        (void)no_undo.add_plate(filled(16, 16, 0));
    } catch (const pp::CoreError& error) {
        threw = error.status() == PP_ERR_INVALID_ARG;
    }
    check(threw, "undo depth zero is rejected");
}

void test_paint_dot() {
    pp::PlateStore store(512, 512);
    const size_t plate = store.add_plate(filled(512, 512, 0));
    const float points[] = {100.5F, 100.5F};
    store.apply_stroke(plate, points, 10.0F, pp::BrushMode::paint);

    const std::vector<uint8_t> mask = store.composite(plate);
    check(store.dirty_tile_count(plate) == 1,
          "a dot inside one tile allocates one tile");
    check(mask[static_cast<size_t>(100) * 512 + 100] == 255,
          "dot centre is Ink=255");
    check(mask[0] == 0, "pixels outside the dot stay Empty=0");
    check(count_value(mask, 255) ==
              count_disc(512, 512, 100.5, 100.5, 10.0),
          "dot coverage matches the analytic disc");
    check(store.undo_depth(plate) == 1, "one stroke pushes one undo entry");
}

void test_erase_dot_and_tile_drop() {
    pp::PlateStore store(512, 512);
    const size_t plate = store.add_plate(filled(512, 512, 255));
    const float points[] = {100.5F, 100.5F};

    store.apply_stroke(plate, points, 10.0F, pp::BrushMode::erase);
    check(store.value_at(plate, 100, 100) == 0,
          "eraser clears the centre to Empty=0");
    check(store.value_at(plate, 0, 0) == 255,
          "eraser leaves remote pixels at Ink=255");
    check(store.dirty_tile_count(plate) == 1, "erasing allocates one tile");

    store.apply_stroke(plate, points, 10.0F, pp::BrushMode::paint);
    check(store.dirty_tile_count(plate) == 0,
          "painting back to the base releases the tile");
    check(store.composite(plate) == filled(512, 512, 255),
          "restored composite equals the base");

    check(store.undo(plate), "undo of the restoring stroke succeeds");
    check(store.dirty_tile_count(plate) == 1,
          "undo brings the erased tile back");
    check(store.value_at(plate, 100, 100) == 0,
          "undo restores the erased hole");

    check(store.undo(plate), "undo of the original erase succeeds");
    check(store.dirty_tile_count(plate) == 0,
          "undoing the first edit releases the tile");
    check(store.value_at(plate, 100, 100) == 255,
          "undoing the first edit restores the base");

    check(store.redo(plate) && store.redo(plate), "two redo steps succeed");
    check(store.dirty_tile_count(plate) == 0,
          "redo of the restoring stroke drops the tile again");
}

void test_stroke_across_tiles() {
    pp::PlateStore store(512, 512);
    const size_t plate = store.add_plate(filled(512, 512, 0));
    const float points[] = {10.0F, 10.0F, 500.0F, 10.0F};
    store.apply_stroke(plate, points, 4.0F, pp::BrushMode::paint);

    check(store.dirty_tile_count(plate) == 2,
          "a stroke across x=256 allocates two tiles");
    check(store.value_at(plate, 10, 10) == 255,
          "stroke start is painted");
    check(store.value_at(plate, 250, 10) == 255,
          "stroke middle is painted");
    check(store.value_at(plate, 500, 10) == 255,
          "stroke end is painted");
    check(store.value_at(plate, 250, 100) == 0,
          "pixels away from the stroke stay empty");

    check(store.undo(plate), "multi-tile stroke can be undone");
    check(store.dirty_tile_count(plate) == 0,
          "multi-tile undo releases both tiles");
    check(store.composite(plate) == filled(512, 512, 0),
          "multi-tile undo restores the base");
    check(store.redo(plate), "multi-tile stroke can be redone");
    check(store.dirty_tile_count(plate) == 2,
          "redo reallocates both tiles");
}

void test_edge_tile_partial() {
    pp::PlateStore store(300, 300);
    const size_t plate = store.add_plate(filled(300, 300, 0));
    const float points[] = {299.5F, 299.5F};
    store.apply_stroke(plate, points, 5.0F, pp::BrushMode::paint);

    check(store.dirty_tile_count(plate) == 1,
          "edge dot allocates the partial corner tile");
    check(store.value_at(plate, 299, 299) == 255,
          "bottom-right pixel is painted");
    check(store.value_at(plate, 0, 0) == 0, "top-left pixel is untouched");
    check(store.composite(plate).size() == 300U * 300U,
          "edge composite keeps the exact image size");
}

void test_redo_cleared_by_new_stroke() {
    pp::PlateStore store(256, 256);
    const size_t plate = store.add_plate(filled(256, 256, 0));
    const float first[] = {50.0F, 50.0F};
    const float second[] = {150.0F, 150.0F};

    store.apply_stroke(plate, first, 5.0F, pp::BrushMode::paint);
    check(store.undo(plate), "first stroke can be undone");
    check(store.can_redo(plate), "redo is available after undo");
    store.apply_stroke(plate, second, 5.0F, pp::BrushMode::paint);
    check(!store.can_redo(plate), "a new stroke clears the redo stack");
    check(store.value_at(plate, 150, 150) == 255,
          "new stroke is applied after undo");
    check(store.value_at(plate, 50, 50) == 0,
          "undone stroke stays undone");
}

void test_undo_depth_cap() {
    pp::PlateStore store(128, 128, 2);
    const size_t plate = store.add_plate(filled(128, 128, 0));
    const float dot_one[] = {20.0F, 20.0F};
    const float dot_two[] = {60.0F, 60.0F};
    const float dot_three[] = {100.0F, 100.0F};
    store.apply_stroke(plate, dot_one, 3.0F, pp::BrushMode::paint);
    store.apply_stroke(plate, dot_two, 3.0F, pp::BrushMode::paint);
    store.apply_stroke(plate, dot_three, 3.0F, pp::BrushMode::paint);

    check(store.undo_depth(plate) == 2, "undo depth is capped at two");
    check(store.undo(plate), "first capped undo succeeds");
    check(store.undo(plate), "second capped undo succeeds");
    check(!store.undo(plate), "the oldest stroke is no longer undoable");
    check(store.value_at(plate, 20, 20) == 255,
          "the dropped oldest stroke remains on the plate");
    check(store.value_at(plate, 60, 60) == 0,
          "the second stroke was undone");
    check(store.value_at(plate, 100, 100) == 0,
          "the third stroke was undone");
}

void test_noop_stroke() {
    pp::PlateStore store(256, 256);
    const size_t plate = store.add_plate(filled(256, 256, 0));
    const float dot[] = {100.0F, 100.0F};
    store.apply_stroke(plate, dot, 6.0F, pp::BrushMode::paint);
    store.apply_stroke(plate, dot, 6.0F, pp::BrushMode::paint);
    check(store.undo_depth(plate) == 1,
          "painting over the same pixels does not add an undo entry");
}

void test_per_plate_isolation() {
    pp::PlateStore store(256, 256);
    const size_t first = store.add_plate(filled(256, 256, 0));
    const size_t second = store.add_plate(filled(256, 256, 0));
    const float dot[] = {100.0F, 100.0F};
    store.apply_stroke(first, dot, 8.0F, pp::BrushMode::paint);

    check(store.value_at(first, 100, 100) == 255,
          "first plate receives the stroke");
    check(store.value_at(second, 100, 100) == 0,
          "second plate is untouched");
    check(store.dirty_tile_count(second) == 0,
          "second plate has no dirty tiles");
    check(!store.can_undo(second), "second plate has no undo history");
}

void test_determinism() {
    pp::PlateStore first_store(256, 256);
    pp::PlateStore second_store(256, 256);
    const size_t first = first_store.add_plate(filled(256, 256, 0));
    const size_t second = second_store.add_plate(filled(256, 256, 0));
    const float points[] = {10.0F, 20.0F, 240.0F, 200.0F};
    first_store.apply_stroke(first, points, 7.5F, pp::BrushMode::paint);
    second_store.apply_stroke(second, points, 7.5F, pp::BrushMode::paint);

    check(first_store.composite(first) == second_store.composite(second),
          "identical strokes produce identical masks");
    check(first_store.dirty_tile_count(first) ==
              second_store.dirty_tile_count(second),
          "identical strokes allocate the same tiles");
}

void test_invalid_strokes() {
    pp::PlateStore store(128, 128);
    const size_t plate = store.add_plate(filled(128, 128, 0));

    const auto expect_invalid = [&](auto&& action, const char* label) {
        bool threw = false;
        try {
            action();
        } catch (const pp::CoreError& error) {
            threw = error.status() == PP_ERR_INVALID_ARG;
        }
        check(threw, label);
    };

    expect_invalid(
        [&] {
            const float odd[] = {1.0F, 2.0F, 3.0F};
            store.apply_stroke(plate, odd, 5.0F, pp::BrushMode::paint);
        },
        "odd point arrays are rejected");

    expect_invalid(
        [&] {
            store.apply_stroke(plate, {}, 5.0F, pp::BrushMode::paint);
        },
        "empty point arrays are rejected");

    expect_invalid(
        [&] {
            const float dot[] = {10.0F, 10.0F};
            store.apply_stroke(plate, dot, 0.0F, pp::BrushMode::paint);
        },
        "zero radius is rejected");

    expect_invalid(
        [&] {
            const float dot[] = {10.0F, 10.0F};
            store.apply_stroke(plate, dot, -3.0F, pp::BrushMode::paint);
        },
        "negative radius is rejected");

    expect_invalid(
        [&] {
            const float dot[] = {std::numeric_limits<float>::quiet_NaN(),
                                 10.0F};
            store.apply_stroke(plate, dot, 3.0F, pp::BrushMode::paint);
        },
        "NaN coordinates are rejected");

    expect_invalid(
        [&] {
            const float dot[] = {10.0F, 10.0F};
            store.apply_stroke(plate, dot, 3.0F,
                               static_cast<pp::BrushMode>(7));
        },
        "unknown brush modes are rejected");

    expect_invalid(
        [&] {
            const float dot[] = {10.0F, 10.0F};
            store.apply_stroke(99, dot, 3.0F, pp::BrushMode::paint);
        },
        "out-of-range plate ids are rejected");

    check(!store.undo(plate), "undo on an empty stack returns false");
    check(!store.redo(plate), "redo on an empty stack returns false");
}

void test_structural_edits() {
    pp::PlateStore store(16, 16);
    const size_t first = store.add_plate(filled(16, 16, 0));
    const size_t second = store.add_plate(filled(16, 16, 255));
    check(first == 0 && second == 1, "structural fixture starts with two plates");

    const float dot[] = {8.0F, 8.0F};
    store.apply_stroke(first, dot, 2.0F, pp::BrushMode::paint);
    check(store.dirty_tile_count(first) == 1,
          "a stroke dirties the base plate before a reset");
    check(store.can_undo(first), "the stroke is undoable before a reset");

    store.reset_plate(first, filled(16, 16, 255));
    check(store.value_at(first, 0, 0) == 255,
          "reset_plate installs the new base mask");
    check(store.dirty_tile_count(first) == 0,
          "reset_plate clears delta tiles");
    check(!store.can_undo(first), "reset_plate clears undo history");

    store.insert_plate(1, filled(16, 16, 0));
    check(store.plate_count() == 3, "insert_plate grows the store");
    check(store.value_at(1, 0, 0) == 0 && store.value_at(2, 0, 0) == 255,
          "insert_plate shifts later ids up");

    store.erase_plate(1);
    check(store.plate_count() == 2 && store.value_at(1, 0, 0) == 255,
          "erase_plate shifts later ids down");

    store.restore_plates(0, filled(16, 16, 255), 1, filled(16, 16, 0));
    check(store.plate_count() == 3, "restore_plates inserts the absorbed plate");
    check(store.value_at(0, 0, 0) == 255 && store.value_at(1, 0, 0) == 0 &&
              store.value_at(2, 0, 0) == 255,
          "restore_plates applies both masks at their indices");

    auto expect_invalid = [&](const char* label,
                              const std::function<void()>& action) {
        bool threw = false;
        try {
            action();
        } catch (const pp::CoreError& error) {
            threw = error.status() == PP_ERR_INVALID_ARG;
        }
        check(threw, label);
    };
    expect_invalid("insert_plate rejects an out-of-range index", [&] {
        store.insert_plate(99, filled(16, 16, 0));
    });
    expect_invalid("erase_plate rejects an out-of-range id", [&] {
        store.erase_plate(99);
    });
    expect_invalid("restore_plates rejects an out-of-range keep id", [&] {
        store.restore_plates(99, filled(16, 16, 0), 0, filled(16, 16, 0));
    });
    expect_invalid("restore_plates rejects an out-of-range insert index", [&] {
        store.restore_plates(0, filled(16, 16, 0), 99, filled(16, 16, 0));
    });
}

}  // namespace

int main() {
    std::printf("PrepressCore W5 mask tests\n");
    test_base_and_validation();
    test_paint_dot();
    test_erase_dot_and_tile_drop();
    test_stroke_across_tiles();
    test_edge_tile_partial();
    test_redo_cleared_by_new_stroke();
    test_undo_depth_cap();
    test_noop_stroke();
    test_per_plate_isolation();
    test_determinism();
    test_invalid_strokes();
    test_structural_edits();

    if (g_failures == 0) {
        std::printf("\nMASK TESTS PASSED\n");
        return 0;
    }
    std::printf("\nMASK TESTS FAILED: %d check(s)\n", g_failures);
    return 1;
}
