#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/hwmeter/hwfold.h"

static hwfold test_fold;
static hwline test_line;
static hwline test_out;

static void hwfold_test_fresh(uint32_t span_ms) {
    memset(&test_line, 0, sizeof test_line);
    test_line.at_ms = 1000;
    test_line.span_ms = span_ms;
    test_line.seen = 1;
    test_line.fold = HWLINE_FOLD_ONE;
    test_line.machine_len = 3;
    memcpy(test_line.machine, "box", 3);
    for (size_t index = 0; index < HWLINE_VALUES; index++) {
        test_line.value[index] = HWLINE_UNKNOWN;
    }
    hwfold_begin(&test_fold);
}

static void hwfold_test_add(ctest_t *test, hwline_column column, int64_t value) {
    test_line.value[column] = value;
    CHECK(test, hwfold_add(&test_fold, &test_line));
    test_line.at_ms += test_line.span_ms;
}

static int64_t hwfold_test_value(ctest_t *test, hwline_fold kind, hwline_column column) {
    CHECK(test, hwfold_line(&test_fold, kind, &test_out));
    CHECK(test, test_out.fold == kind);
    return test_out.value[column];
}

static void hwfold_test_unknown_seconds(ctest_t *test) {
    hwfold_test_fresh(1000);
    for (int64_t second = 0; second < 60; second++) {
        hwfold_test_add(test, HWLINE_MEM_FREE, second < 10 ? HWLINE_UNKNOWN : second * 100);
    }
    CHECK_EQ_I64(test, hwfold_test_value(test, HWLINE_FOLD_MEAN, HWLINE_MEM_FREE), 3450);
    CHECK_EQ_U64(test, test_out.seen, 60);
    CHECK_EQ_U64(test, test_out.span_ms, 60000);
    CHECK_EQ_I64(test, test_out.at_ms, 60000);
    CHECK_EQ_MEM(test, test_out.machine, test_out.machine_len, "box", 3);
    CHECK_EQ_I64(test, test_out.value[HWLINE_MEM_SIZE], HWLINE_UNKNOWN);
    CHECK_EQ_I64(test, hwfold_test_value(test, HWLINE_FOLD_MIN, HWLINE_MEM_FREE), 1000);
    CHECK_EQ_I64(test, test_out.value[HWLINE_MEM_SIZE], HWLINE_UNKNOWN);
    CHECK_EQ_I64(test, hwfold_test_value(test, HWLINE_FOLD_MAX, HWLINE_MEM_FREE), 5900);
    CHECK_EQ_I64(test, test_out.value[HWLINE_MEM_SIZE], HWLINE_UNKNOWN);
}

static void hwfold_test_weighted(ctest_t *test) {
    hwfold_test_fresh(1000);
    hwfold_test_add(test, HWLINE_CPU_OURS, 100);
    test_line.span_ms = 3000;
    hwfold_test_add(test, HWLINE_CPU_OURS, 500);
    CHECK_EQ_I64(test, hwfold_test_value(test, HWLINE_FOLD_MEAN, HWLINE_CPU_OURS), 400);
    CHECK_EQ_U64(test, test_out.span_ms, 4000);
}

static void hwfold_test_lost_is_a_sum(ctest_t *test) {
    static const hwline_fold kinds[] = {HWLINE_FOLD_MEAN, HWLINE_FOLD_MIN, HWLINE_FOLD_MAX};
    hwfold_test_fresh(1000);
    for (uint32_t second = 0; second < 60; second++) {
        test_line.value[HWLINE_BENT] = second < 2 ? 2 : 0;
        hwfold_test_add(test, HWLINE_LOST, second == 7 ? 3 : 0);
    }
    for (size_t index = 0; index < sizeof kinds / sizeof kinds[0]; index++) {
        CHECK_EQ_I64(test, hwfold_test_value(test, kinds[index], HWLINE_LOST), 3);
        CHECK_EQ_I64(test, test_out.value[HWLINE_BENT], 4);
    }
    hwfold_test_fresh(1000);
    hwfold_test_add(test, HWLINE_LOST, INT64_MAX);
    hwfold_test_add(test, HWLINE_LOST, 1);
    CHECK_EQ_I64(test, hwfold_test_value(test, HWLINE_FOLD_MIN, HWLINE_LOST), INT64_MAX);
    CHECK_EQ_I64(test, test_out.value[HWLINE_BENT], HWLINE_UNKNOWN);
}

static void hwfold_test_mean_adds_up(ctest_t *test) {
    static const int64_t rows[3][4] = {{100, 33, 34, 33}, {101, 34, 33, 34}, {100, 34, 32, 34}};
    hwfold_test_fresh(1000);
    for (size_t row = 0; row < 3; row++) {
        test_line.value[HWLINE_MEM_SIZE] = rows[row][0];
        test_line.value[HWLINE_MEM_OURS] = rows[row][1];
        test_line.value[HWLINE_MEM_OTHERS] = rows[row][2];
        hwfold_test_add(test, HWLINE_MEM_FREE, rows[row][3]);
    }
    CHECK_EQ_I64(test, hwfold_test_value(test, HWLINE_FOLD_MEAN, HWLINE_MEM_SIZE), 100);
    CHECK_EQ_I64(test, test_out.value[HWLINE_MEM_OURS], 33);
    CHECK_EQ_I64(test, test_out.value[HWLINE_MEM_FREE], 33);
    CHECK_EQ_I64(test, test_out.value[HWLINE_MEM_OTHERS], 34);
    test_line.value[HWLINE_MEM_OURS] = HWLINE_UNKNOWN;
    test_line.value[HWLINE_MEM_OTHERS] = HWLINE_UNKNOWN;
    hwfold_test_add(test, HWLINE_MEM_FREE, 34);
    CHECK_EQ_I64(test, hwfold_test_value(test, HWLINE_FOLD_MEAN, HWLINE_MEM_OTHERS), 33);
}

static void hwfold_test_largest_values(ctest_t *test) {
    hwfold_test_fresh(UINT32_MAX - 1u);
    hwfold_test_add(test, HWLINE_READ_KIB, INT64_MAX);
    test_line.span_ms = 1;
    hwfold_test_add(test, HWLINE_READ_KIB, INT64_MAX);
    CHECK_EQ_I64(test, hwfold_test_value(test, HWLINE_FOLD_MEAN, HWLINE_READ_KIB), INT64_MAX);
    CHECK(test, !hwfold_add(&test_fold, &test_line));
    CHECK_EQ_U64(test, test_fold.seen, 2);
}

static void hwfold_test_refused(ctest_t *test) {
    hwfold_test_fresh(1000);
    CHECK(test, !hwfold_line(&test_fold, HWLINE_FOLD_MEAN, &test_out));
    hwfold_test_add(test, HWLINE_CPU_SIZE, 1);
    CHECK(test, !hwfold_line(&test_fold, HWLINE_FOLD_ONE, &test_out));
    CHECK(test, !hwfold_line(&test_fold, HWLINE_FOLD_MEAN, NULL));
    test_line.machine[0] = 'f';
    CHECK(test, !hwfold_add(&test_fold, &test_line));
    test_line.machine[0] = 'b';
    test_line.fold = HWLINE_FOLD_MEAN;
    CHECK(test, !hwfold_add(&test_fold, &test_line));
    test_line.fold = HWLINE_FOLD_ONE;
    test_line.span_ms = 0;
    CHECK(test, !hwfold_add(&test_fold, &test_line));
    test_line.span_ms = 1000;
    test_line.value[HWLINE_DISK1_HEAT] = -2;
    CHECK(test, !hwfold_add(&test_fold, &test_line));
    CHECK(test, !hwfold_add(&test_fold, NULL));
    CHECK_EQ_U64(test, test_fold.seen, 1);
}

CTEST_SUITE(
    "hwfold",
    {"unknown_seconds", hwfold_test_unknown_seconds},
    {"weighted", hwfold_test_weighted},
    {"lost_is_a_sum", hwfold_test_lost_is_a_sum},
    {"mean_adds_up", hwfold_test_mean_adds_up},
    {"largest_values", hwfold_test_largest_values},
    {"refused", hwfold_test_refused})
