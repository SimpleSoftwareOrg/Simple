#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/hwmeter/hwjudge.h"

enum { TEST_LINES = 40, TEST_ORIGIN_MS = 1000000, TEST_TEXT = 65536, TEST_IDLE = 100, TEST_NONE = 99 };

static hwline test_line;
static char test_text[TEST_TEXT];
static char test_rows[1024];

typedef struct test_report {
    hwline_column column;
    int64_t busy;
    uint32_t missing;
    uint32_t empty;
} test_report;

static const test_report test_exact = {HWLINE_CPU_OURS, 1100, TEST_NONE, TEST_NONE};
static const hwtruth test_cpu = {HWTRUTH_CPU, {TEST_ORIGIN_MS + 10300, TEST_ORIGIN_MS + 10900, TEST_ORIGIN_MS + 30900, 1000}};

static core_str_t judge_test_lines(ctest_t *test, const test_report *report) {
    core_buf_t into;
    CHECK(test, core_buf_init(&into, test_text, sizeof test_text));
    CHECK(test, hwline_write_header(&into));
    for (uint32_t index = 1; index < TEST_LINES; index++) {
        memset(&test_line, 0, sizeof test_line);
        test_line.at_ms = TEST_ORIGIN_MS + (int64_t)index * 1000;
        test_line.span_ms = 1000;
        test_line.seen = 1;
        test_line.fold = HWLINE_FOLD_ONE;
        test_line.machine[0] = 'a';
        test_line.machine_len = 1;
        test_line.value[report->column] = index > 11 && index <= 30 ? report->busy : TEST_IDLE;
        if (index == report->empty) {
            test_line.value[report->column] = HWLINE_UNKNOWN;
        }
        CHECK(test, index == report->missing || hwline_write(&into, &test_line));
    }
    return core_buf_str(&into);
}

static hwjudge_verdict judge_test_verdict(ctest_t *test, const test_report *report, const hwtruth *truth) {
    return hwjudge_step(judge_test_lines(test, report), truth, &test_line).verdict;
}

static hwjudge_verdict judge_test_busy(ctest_t *test, int64_t busy) {
    test_report report = test_exact;
    report.busy = busy;
    return judge_test_verdict(test, &report, &test_cpu);
}

static void judge_test_five_percent(ctest_t *test) {
    CHECK_EQ_I64(test, judge_test_busy(test, 1100), HWJUDGE_GOOD);
    CHECK_EQ_I64(test, judge_test_busy(test, 1100 + 40), HWJUDGE_GOOD);
    CHECK_EQ_I64(test, judge_test_busy(test, 1100 - 40), HWJUDGE_GOOD);
    CHECK_EQ_I64(test, judge_test_busy(test, 1100 + 60), HWJUDGE_OFF);
    CHECK_EQ_I64(test, judge_test_busy(test, 1100 - 60), HWJUDGE_OFF);
    CHECK_EQ_I64(test, judge_test_busy(test, 0), HWJUDGE_OFF);
}

static void judge_test_empty(ctest_t *test) {
    test_report report = test_exact;
    for (uint32_t index = 6; index <= 30; index++) {
        report.empty = index;
        CHECK_EQ_I64(test, judge_test_verdict(test, &report, &test_cpu), index == 11 ? HWJUDGE_GOOD : HWJUDGE_EMPTY);
    }
    report.empty = 5;
    CHECK_EQ_I64(test, judge_test_verdict(test, &report, &test_cpu), HWJUDGE_GOOD);
}

static void judge_test_missing(ctest_t *test) {
    test_report report = test_exact;
    for (uint32_t index = 6; index <= 31; index++) {
        report.missing = index;
        CHECK_EQ_I64(test, judge_test_verdict(test, &report, &test_cpu), HWJUDGE_MISSING);
    }
    report.missing = 5;
    CHECK_EQ_I64(test, judge_test_verdict(test, &report, &test_cpu), HWJUDGE_GOOD);
    report.missing = 32;
    CHECK_EQ_I64(test, judge_test_verdict(test, &report, &test_cpu), HWJUDGE_GOOD);
    CHECK_EQ_I64(test, hwjudge_step(core_str_from_cstr(""), &test_cpu, &test_line).verdict, HWJUDGE_MISSING);
}

static void judge_test_ends_early(ctest_t *test) {
    core_str_t lines = judge_test_lines(test, &test_exact);
    const char *last = strstr(test_text, "\n1030000,");
    CHECK(test, last != NULL);
    lines.len = (size_t)(last - lines.ptr) + 1u;
    CHECK_EQ_I64(test, hwjudge_step(lines, &test_cpu, &test_line).verdict, HWJUDGE_MISSING);
}

static void judge_test_cache(ctest_t *test) {
    test_report report = {HWLINE_MEM_OURS, TEST_IDLE, TEST_NONE, TEST_NONE};
    hwtruth truth = test_cpu;
    truth.kind = HWTRUTH_CACHE;
    CHECK_EQ_I64(test, judge_test_verdict(test, &report, &truth), HWJUDGE_GOOD);
    report.busy = TEST_IDLE + 40;
    CHECK_EQ_I64(test, judge_test_verdict(test, &report, &truth), HWJUDGE_GOOD);
    report.busy = TEST_IDLE + 60;
    CHECK_EQ_I64(test, judge_test_verdict(test, &report, &truth), HWJUDGE_OFF);
    truth.kind = HWTRUTH_TMPFS;
    CHECK_EQ_I64(test, judge_test_verdict(test, &report, &truth), HWJUDGE_OFF);
    report.busy = 1100;
    CHECK_EQ_I64(test, judge_test_verdict(test, &report, &truth), HWJUDGE_GOOD);
}

static void judge_test_disk(ctest_t *test) {
    test_report report = {HWLINE_WRITE_KIB_OURS, 1100, TEST_NONE, TEST_NONE};
    hwtruth truth = test_cpu;
    truth.kind = HWTRUTH_DISK;
    CHECK_EQ_I64(test, judge_test_verdict(test, &report, &truth), HWJUDGE_GOOD);
    report.busy = 1100 + 60;
    CHECK_EQ_I64(test, judge_test_verdict(test, &report, &truth), HWJUDGE_OFF);
    CHECK_EQ_I64(test, judge_test_verdict(test, &test_exact, &truth), HWJUDGE_OFF);
}

static bool judge_test_all(ctest_t *test, const char *truths) {
    core_buf_t rows;
    core_str_t lines = judge_test_lines(test, &test_exact);
    CHECK(test, core_buf_init(&rows, test_rows, sizeof test_rows));
    return hwjudge_all(lines, core_str_from_cstr(truths), &test_line, &rows);
}

static void judge_test_rows(ctest_t *test) {
    CHECK(test, judge_test_all(test, "cpu 1010300 1010900 1030900 1020\n"));
    CHECK_EQ_STR(test, test_rows, "cpu: did 1020, report moved 1000, off per mille 19, good\n");
    CHECK(test, !judge_test_all(test, "memory 1010300 1010900 1030900 1000\ncpu 1010300 1010900 1030900 1000\n"));
    CHECK_EQ_STR(test, test_rows,
                 "memory: did 1000, report moved 0, off per mille 1000, BAD: too far off\n"
                 "cpu: did 1000, report moved 1000, off per mille 0, good\n");
    CHECK(test, !judge_test_all(test, "cpu 1010300 1010900 1090900 1000\n"));
    CHECK_EQ_STR(test, test_rows, "cpu: did 1000, BAD: a second is missing\n");
}

static void judge_test_truth_refused(ctest_t *test) {
    static const char *const refused[] = {
        "", "\n", "cpu 1010300 1010900 1030900 1000", "disc 1010300 1010900 1030900 1000\n", "cpu 1010300 1010900 1030900\n",
        "cpu 1010300 1010900 1030900 1000 1\n", "cpu 1010300 1010900 1030900 0\n", "cpu 1010900 1010300 1030900 1000\n",
        "cpu 1010300 1010900 1010900 1000\n", "cpu 1010300 1010900 1030900 -5\n", "cpu\n",
    };
    for (size_t index = 0; index < sizeof refused / sizeof refused[0]; index++) {
        CHECK(test, !judge_test_all(test, refused[index]));
    }
}

CTEST_SUITE(
    "judge",
    {"five_percent", judge_test_five_percent},
    {"empty", judge_test_empty},
    {"missing", judge_test_missing},
    {"ends_early", judge_test_ends_early},
    {"cache", judge_test_cache},
    {"disk", judge_test_disk},
    {"rows", judge_test_rows},
    {"truth_refused", judge_test_truth_refused})
