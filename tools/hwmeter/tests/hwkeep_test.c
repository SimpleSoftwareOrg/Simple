#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/hwmeter/tests/hwfolder.h"

enum { TEST_MINUTE_MS = 60000, TEST_SECOND_MS = 1000, TEST_STEPS = 24 };

static const uint64_t test_enough = UINT64_C(2147483648);
static hwfolder_run test_run;
static hwfolder_run test_earlier;
static hwline test_line;

static void hwkeep_test_minutes(hwfolder_run *run, int64_t first, int64_t count) {
    for (int64_t minute = first; minute < first + count; minute++) {
        hwfolder_minute(run, HWFOLDER_START_S * INT64_C(1000) + minute * TEST_MINUTE_MS);
    }
}

static const char *hwkeep_test_row(const char *text, uint32_t row) {
    for (uint32_t index = 0; index < row; index++) {
        const char *end = strchr(text, '\n');
        text = end == NULL ? "" : end + 1;
    }
    return text;
}

static void hwkeep_test_read(ctest_t *test, const char *name, uint32_t row) {
    const char *text = hwkeep_test_row(hwfolder_text(name), row);
    const char *end = strchr(text, '\n');
    CHECK(test, end != NULL && hwline_read((core_str_t){text, (size_t)(end - text) + 1u}, &test_line));
}

static void hwkeep_test_once_a_minute(ctest_t *test) {
    hwfolder_begin(&test_run, hwfolder_open());
    hwkeep_test_minutes(&test_run, 0, 1);
    CHECK_EQ_I64(test, hwfolder_count(HWNAME_SECONDS).files + hwfolder_count(HWNAME_MINUTES).files, 0);
    hwkeep_test_minutes(&test_run, 1, 1);
    CHECK_EQ_I64(test, hwfolder_count(HWNAME_SECONDS).lines, 60);
    CHECK_EQ_I64(test, hwfolder_count(HWNAME_MINUTES).lines, 3);
    CHECK(test, hwkeep_flush(&test_run.keep));
    CHECK_EQ_I64(test, hwfolder_count(HWNAME_SECONDS).files, 1);
    CHECK(test, strncmp(hwfolder_text("hw1s-20260101T120000000.csv"), "at_ms,", 6) == 0);
    hwkeep_test_read(test, "hw1s-20260101T120000000.csv", 1);
    CHECK_EQ_I64(test, test_line.at_ms, HWFOLDER_START_S * INT64_C(1000));
    hwkeep_test_read(test, "hw1s-20260101T120000000.csv", 61);
    CHECK_EQ_I64(test, test_line.at_ms, HWFOLDER_START_S * INT64_C(1000) + TEST_MINUTE_MS);
    hwkeep_test_read(test, "hw1m-20260101T120000000.csv", 4);
    CHECK(test, test_line.fold == HWLINE_FOLD_MEAN);
    CHECK_EQ_U64(test, test_line.seen, 60);
    CHECK_EQ_I64(test, test_line.value[HWLINE_MEM_FREE], 1000);
    CHECK(test, hwfolder_balanced(&test_run));
    CHECK(test, hwkeep_flush(&test_run.keep) && hwfolder_balanced(&test_run));
}

static void hwkeep_test_new_files(ctest_t *test) {
    hwfolder_begin(&test_run, hwfolder_open());
    hwfolder_add(&test_run, HWFOLDER_START_S * INT64_C(1000) - 1, TEST_SECOND_MS);
    hwfolder_add(&test_run, HWFOLDER_START_S * INT64_C(1000), TEST_SECOND_MS);
    hwfolder_add(&test_run, HWFOLDER_START_S * INT64_C(1000) + INT64_C(12) * 60 * TEST_MINUTE_MS - 1, TEST_SECOND_MS);
    hwfolder_add(&test_run, HWFOLDER_START_S * INT64_C(1000) + INT64_C(12) * 60 * TEST_MINUTE_MS, TEST_SECOND_MS);
    CHECK(test, hwkeep_flush(&test_run.keep));
    CHECK(test, hwfolder_has("hw1s-20260101T115959999.csv") && hwfolder_has("hw1s-20260101T120000000.csv"));
    CHECK(test, hwfolder_has("hw1s-20260101T235959999.csv") && hwfolder_has("hw1s-20260102T000000000.csv"));
    CHECK(test, hwfolder_has("hw1m-20260101T115959999.csv") && hwfolder_has("hw1m-20260102T000000000.csv"));
    CHECK_EQ_I64(test, hwfolder_count(HWNAME_MINUTES).files, 2);
}

static void hwkeep_test_never_again(ctest_t *test) {
    ports_kfs_t folder = hwfolder_open();
    hwfolder_begin(&test_earlier, folder);
    hwkeep_test_minutes(&test_earlier, 0, 1);
    CHECK(test, hwkeep_flush(&test_earlier.keep));
    hwfolder_remember();
    hwfolder_begin(&test_run, folder);
    hwkeep_test_minutes(&test_run, 0, 1);
    CHECK(test, !hwkeep_flush(&test_run.keep));
    CHECK(test, hwfolder_unchanged());
    hwkeep_test_minutes(&test_run, 1, 1);
    CHECK(test, hwkeep_flush(&test_run.keep));
    CHECK(test, hwfolder_unchanged());
    hwkeep_test_read(test, "hw1s-20260101T120100000.csv", 1);
    CHECK_EQ_I64(test, test_line.value[HWLINE_LOST], 63);
    hwkeep_test_read(test, "hw1s-20260101T120100000.csv", 2);
    CHECK_EQ_I64(test, test_line.value[HWLINE_LOST], 0);
    hwkeep_test_read(test, "hw1m-20260101T120100000.csv", 1);
    CHECK_EQ_I64(test, test_line.value[HWLINE_LOST], 63);
}

static void hwkeep_test_little_room(ctest_t *test) {
    hwfolder_begin(&test_run, hwfolder_open());
    hwfolder_free(test_enough - 1u);
    hwkeep_test_minutes(&test_run, 0, 2);
    CHECK(test, !hwkeep_flush(&test_run.keep));
    CHECK_EQ_I64(test, hwfolder_count(HWNAME_SECONDS).files, 0);
    CHECK_EQ_I64(test, hwfolder_count(HWNAME_MINUTES).lines, 6);
    hwkeep_test_read(test, "hw1m-20260101T120000000.csv", 6);
    CHECK_EQ_I64(test, test_line.value[HWLINE_LOST], 60);
    CHECK(test, hwfolder_balanced(&test_run));
    hwfolder_free(test_enough);
    hwkeep_test_minutes(&test_run, 2, 1);
    CHECK(test, hwkeep_flush(&test_run.keep));
    hwkeep_test_read(test, "hw1s-20260101T120200000.csv", 1);
    CHECK_EQ_I64(test, test_line.value[HWLINE_LOST], 120);
    CHECK(test, hwfolder_balanced(&test_run));
}

static void hwkeep_test_after_fault(ctest_t *test, simfs_fault_kind_t kind, uint64_t arg) {
    ports_kfs_t folder = hwfolder_open();
    hwfolder_begin(&test_earlier, folder);
    hwkeep_test_minutes(&test_earlier, 0, 2);
    CHECK(test, hwkeep_flush(&test_earlier.keep));
    hwfolder_remember();
    hwfolder_begin(&test_run, folder);
    hwfolder_fault(kind, arg);
    hwkeep_test_minutes(&test_run, 2, 3);
    (void)hwkeep_flush(&test_run.keep);
    test_run.given += test_earlier.given;
    test_run.minutes += test_earlier.minutes;
    CHECK(test, hwfolder_unchanged());
    CHECK(test, hwfolder_balanced(&test_run));
    CHECK_EQ_I64(test, hwfolder_count(HWNAME_SECONDS).empty + hwfolder_count(HWNAME_MINUTES).empty, 0);
    hwfolder_fault(SIMFS_FAULT_NONE, 0);
    hwkeep_test_minutes(&test_run, 5, 1);
    CHECK(test, hwkeep_flush(&test_run.keep));
    CHECK(test, hwfolder_unchanged());
    CHECK(test, hwfolder_balanced(&test_run));
}

static void hwkeep_test_full_disk(ctest_t *test) {
    hwkeep_test_after_fault(test, SIMFS_FAULT_NO_SPACE, 0);
    CHECK_EQ_I64(test, hwfolder_count(HWNAME_SECONDS).lost, 3 * 63);
    CHECK_EQ_I64(test, hwfolder_count(HWNAME_MINUTES).lost, 3 * 63);
    CHECK_EQ_I64(test, hwfolder_count(HWNAME_SECONDS).files, 2);
    CHECK_EQ_I64(test, hwfolder_count(HWNAME_MINUTES).files, 2);
    hwkeep_test_after_fault(test, SIMFS_FAULT_NO_SPACE, 30000);
}

static void hwkeep_test_torn_append(ctest_t *test) {
    size_t header = 0;
    size_t line;
    hwkeep_test_after_fault(test, SIMFS_FAULT_TORN_APPEND, 0);
    CHECK_EQ_I64(test, hwfolder_count(HWNAME_SECONDS).lost, 60);
    header = (size_t)(hwkeep_test_row(hwfolder_text("hw1s-20260101T120000000.csv"), 1) - hwfolder_text("hw1s-20260101T120000000.csv"));
    line = (size_t)(hwkeep_test_row(hwfolder_text("hw1s-20260101T120000000.csv"), 2) - hwkeep_test_row(hwfolder_text("hw1s-20260101T120000000.csv"), 1));
    hwkeep_test_after_fault(test, SIMFS_FAULT_TORN_APPEND, header - 1u);
    CHECK_EQ_I64(test, hwfolder_count(HWNAME_SECONDS).lost, 60);
    hwkeep_test_after_fault(test, SIMFS_FAULT_TORN_APPEND, header + 2u * line - 1u);
    CHECK_EQ_I64(test, hwfolder_count(HWNAME_SECONDS).lost, 59);
    hwkeep_test_after_fault(test, SIMFS_FAULT_TORN_APPEND, header + 2u * line);
    CHECK_EQ_I64(test, hwfolder_count(HWNAME_SECONDS).lost, 58);
    CHECK_EQ_I64(test, hwfolder_count(HWNAME_MINUTES).lost, 58);
}

static void hwkeep_test_every_step(ctest_t *test) {
    for (uint64_t step = 1; step <= TEST_STEPS; step++) {
        hwkeep_test_after_fault(test, SIMFS_FAULT_CRASH, step);
        hwkeep_test_after_fault(test, SIMFS_FAULT_FSYNC_IO, step);
    }
}

static void hwkeep_test_many_lines(ctest_t *test) {
    hwfolder_begin(&test_run, hwfolder_open());
    for (int64_t line = 0; line < HWKEEP_LINES_MAX + 1; line++) {
        for (uint32_t column = 0; column < HWLINE_VALUES; column++) {
            test_run.line.value[column] = INT64_MAX;
        }
        hwfolder_add(&test_run, HWFOLDER_START_S * INT64_C(1000) + line * 500, 500);
    }
    CHECK_EQ_I64(test, hwfolder_count(HWNAME_SECONDS).lines, HWKEEP_LINES_MAX);
    CHECK(test, hwkeep_flush(&test_run.keep));
    CHECK_EQ_I64(test, hwfolder_count(HWNAME_SECONDS).lines, HWKEEP_LINES_MAX + 1);
    hwfolder_add(&test_run, -1, TEST_SECOND_MS);
    hwfolder_add(&test_run, HWFOLDER_START_S * INT64_C(1000), TEST_SECOND_MS);
    CHECK_EQ_I64(test, test_run.line.value[HWLINE_LOST], 1);
    CHECK(test, hwkeep_flush(&test_run.keep));
}

CTEST_SUITE(
    "hwkeep",
    {"once_a_minute", hwkeep_test_once_a_minute},
    {"new_files", hwkeep_test_new_files},
    {"never_again", hwkeep_test_never_again},
    {"little_room", hwkeep_test_little_room},
    {"full_disk", hwkeep_test_full_disk},
    {"torn_append", hwkeep_test_torn_append},
    {"every_step", hwkeep_test_every_step},
    {"many_lines", hwkeep_test_many_lines})
