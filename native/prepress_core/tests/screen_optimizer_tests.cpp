/*
 * W9b S5 Screen Optimizer tests.
 *
 * Covers the pure merge planner: closest-pair selection, keep rules, coverage
 * union, target-count/nearest modes, disabled plates, determinism, and option
 * validation. Links the internal separation module directly (no C ABI).
 */

#include "color/delta_e2000.h"
#include "core/error.h"
#include "separation/screen_optimizer.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <limits>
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

void check_near(double actual, double expected, double tolerance,
                const char* label) {
    if (std::abs(actual - expected) <= tolerance) {
        std::printf("[PASS] %s (%.4f)\n", label, actual);
    } else {
        std::printf("[FAIL] %s (expected %.4f +/- %.4f, got %.4f)\n", label,
                    expected, tolerance, actual);
        ++g_failures;
    }
}

pp::OptimizeEntry entry(uint32_t id, double l, uint32_t coverage,
                        bool enabled = true) {
    pp::OptimizeEntry value;
    value.plate_id = id;
    value.lab = pp::LabColor{l, 0.0, 0.0};
    value.coverage_permille = coverage;
    value.enabled = enabled;
    return value;
}

void test_closest_pair_and_keep() {
    const std::vector<pp::OptimizeEntry> entries{
        entry(0, 10.0, 100),
        entry(1, 10.0, 500),
        entry(2, 80.0, 900),
    };
    pp::OptimizeOptions options;
    options.mode = pp::OptimizeMode::close_pairs;
    options.max_delta_e = 2.0;

    const pp::OptimizePlan plan = pp::plan_optimizer(entries, options);

    check(plan.steps.size() == 1, "one close pair produces one merge");
    if (plan.steps.size() == 1) {
        const pp::MergeStep& step = plan.steps.front();
        check(step.keep_plate_id == 1, "higher coverage plate is kept");
        check(step.merge_plate_id == 0, "lower coverage plate is absorbed");
        check_near(step.delta_e, 0.0, 1e-9, "identical colors report zero dE");
        // 0.1 + 0.5 - 0.1*0.5 = 0.55 -> 550 permille.
        check(step.merged_coverage_permille == 550,
              "merged coverage uses the union estimate");
    }
}

void test_threshold_stops() {
    const std::vector<pp::OptimizeEntry> entries{
        entry(0, 0.0, 200),
        entry(1, 100.0, 300),
    };
    pp::OptimizeOptions options;
    options.mode = pp::OptimizeMode::close_pairs;
    options.max_delta_e = 2.0;

    const double distance = pp::delta_e2000(entries[0].lab, entries[1].lab);
    check(distance > 2.0, "fixture colors are farther apart than the threshold");
    check(pp::plan_optimizer(entries, options).steps.empty(),
          "close_pairs keeps distant plates apart");
}

void test_nearest_single_merge() {
    const std::vector<pp::OptimizeEntry> entries{
        entry(0, 20.0, 100),
        entry(1, 20.0, 100),
        entry(2, 20.0, 100),
    };
    pp::OptimizeOptions options;
    options.mode = pp::OptimizeMode::nearest;
    options.max_delta_e = 6.0;

    const pp::OptimizePlan plan = pp::plan_optimizer(entries, options);
    check(plan.steps.size() == 1, "nearest performs at most one merge");
    if (plan.steps.size() == 1) {
        check(plan.steps.front().keep_plate_id == 0,
              "equal coverage keeps the lower plate id");
        check(plan.steps.front().merge_plate_id == 1,
              "equal pair tie picks the first pair in id order");
    }
}

void test_target_count() {
    std::vector<pp::OptimizeEntry> entries{
        entry(0, 30.0, 100),
        entry(1, 30.0, 100),
        entry(2, 30.0, 100),
        entry(3, 30.0, 100),
    };
    pp::OptimizeOptions options;
    options.mode = pp::OptimizeMode::target_count;
    options.target_count = 2;

    const pp::OptimizePlan plan = pp::plan_optimizer(entries, options);
    check(plan.steps.size() == 2, "target_count merges down to the target");
    check(entries.size() - plan.steps.size() == 2,
          "two plates remain after the plan is applied");

    options.target_count = 4;
    check(pp::plan_optimizer(entries, options).steps.empty(),
          "a target already met produces no merges");

    options.target_count = 1;
    check(pp::plan_optimizer(entries, options).steps.size() == 3,
          "target_count of one merges every enabled plate");
}

void test_disabled_is_ignored() {
    const std::vector<pp::OptimizeEntry> entries{
        entry(0, 40.0, 100),
        entry(1, 40.0, 500, false),
        entry(2, 90.0, 200),
    };
    pp::OptimizeOptions options;
    options.mode = pp::OptimizeMode::close_pairs;
    options.max_delta_e = 6.0;

    check(pp::plan_optimizer(entries, options).steps.empty(),
          "disabled plates are never merge candidates");

    const std::vector<pp::OptimizeEntry> all_disabled{
        entry(0, 40.0, 100, false),
        entry(1, 40.0, 100, false),
    };
    check(pp::plan_optimizer(all_disabled, options).steps.empty(),
          "a fully disabled plate list has nothing to merge");
}

void test_coverage_union_cap() {
    const std::vector<pp::OptimizeEntry> entries{
        entry(0, 50.0, 1000),
        entry(1, 50.0, 1000),
    };
    pp::OptimizeOptions options;
    options.mode = pp::OptimizeMode::nearest;
    options.max_delta_e = 6.0;

    const pp::OptimizePlan plan = pp::plan_optimizer(entries, options);
    check(plan.steps.size() == 1, "full-coverage plates still merge");
    if (plan.steps.size() == 1) {
        check(plan.steps.front().merged_coverage_permille == 1000,
              "merged coverage is clamped to 1000 permille");
    }
}

void test_determinism() {
    std::vector<pp::OptimizeEntry> entries{
        entry(0, 10.0, 100),
        entry(1, 10.0, 400),
        entry(2, 30.0, 300),
        entry(3, 30.0, 200),
    };
    pp::OptimizeOptions options;
    options.mode = pp::OptimizeMode::target_count;
    options.target_count = 2;

    const pp::OptimizePlan first = pp::plan_optimizer(entries, options);
    const pp::OptimizePlan second = pp::plan_optimizer(entries, options);

    check(first.steps.size() == second.steps.size(),
          "planning twice yields the same step count");
    for (size_t i = 0; i < first.steps.size() && i < second.steps.size(); ++i) {
        check(first.steps[i].keep_plate_id == second.steps[i].keep_plate_id &&
                  first.steps[i].merge_plate_id ==
                      second.steps[i].merge_plate_id &&
                  first.steps[i].delta_e == second.steps[i].delta_e,
              "planning twice yields identical steps");
    }
}

void test_invalid_options() {
    const std::vector<pp::OptimizeEntry> entries{
        entry(0, 10.0, 100),
        entry(1, 10.0, 100),
    };

    auto expect_invalid = [&](pp::OptimizeOptions options, const char* label) {
        bool threw = false;
        try {
            (void)pp::plan_optimizer(entries, options);
        } catch (const pp::CoreError& error) {
            threw = error.status() == PP_ERR_INVALID_ARG;
        }
        check(threw, label);
    };

    pp::OptimizeOptions options;
    options.mode = static_cast<pp::OptimizeMode>(9);
    expect_invalid(options, "unknown modes are rejected");

    options = pp::OptimizeOptions{};
    options.max_delta_e = 0.0;
    expect_invalid(options, "zero max_delta_e is rejected");

    options = pp::OptimizeOptions{};
    options.max_delta_e = std::numeric_limits<double>::quiet_NaN();
    expect_invalid(options, "NaN max_delta_e is rejected");

    options = pp::OptimizeOptions{};
    options.mode = pp::OptimizeMode::target_count;
    options.target_count = 0;
    expect_invalid(options, "target_count zero is rejected");
}

}  // namespace

int main() {
    std::printf("PrepressCore W9b Screen Optimizer tests\n");
    test_closest_pair_and_keep();
    test_threshold_stops();
    test_nearest_single_merge();
    test_target_count();
    test_disabled_is_ignored();
    test_coverage_union_cap();
    test_determinism();
    test_invalid_options();

    if (g_failures == 0) {
        std::printf("\nSCREEN OPTIMIZER TESTS PASSED\n");
        return 0;
    }
    std::printf("\nSCREEN OPTIMIZER TESTS FAILED: %d check(s)\n", g_failures);
    return 1;
}
