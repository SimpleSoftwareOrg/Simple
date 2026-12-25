#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/hwmeter/hwstore.h"
#include "tools/hwmeter/tests/hwfolder.h"
#include "tools/hwmeter/tests/hwtree.h"

enum { TEST_STARTED_MS = 7300, TEST_WORDS = 5, TEST_APPEND_MS = 4000 };

typedef struct test_world {
    int64_t steady_ms;
    int64_t stop_ms;
    bool clock_fails;
    bool folder_missing;
    char complaint[128];
} test_world;

static test_world world;
static hwloop test_loop;
static hwstore test_store;
static hwline test_line;
static char test_usage[128];
static char test_words[TEST_WORDS][64];
static const char test_file[] = "hw1s-20260101T120009000.csv";

static bool test_now(void *ctx, hwloop_now *now) {
    (void)ctx;
    *now = (hwloop_now){world.steady_ms, HWFOLDER_START_S * INT64_C(1000) + world.steady_ms, world.steady_ms * 4};
    return !(world.clock_fails && world.steady_ms >= world.stop_ms);
}

static bool test_wait_until(void *ctx, int64_t steady_ms) {
    (void)ctx;
    world.steady_ms = steady_ms > world.steady_ms ? steady_ms : world.steady_ms;
    (void)snprintf(test_usage, sizeof test_usage, "usage_usec %lld\nnr_periods 0\nnr_throttled 0\n", (long long)world.steady_ms * 1500);
    hwtree_put("/sys/fs/cgroup/work/box/cpu.stat", test_usage);
    return true;
}

static bool test_complain(void *ctx, core_str_t text) {
    (void)ctx;
    (void)snprintf(world.complaint, sizeof world.complaint, "%s", text.ptr);
    return true;
}

static bool test_stopping(void *ctx) {
    (void)ctx;
    return !world.clock_fails && world.steady_ms >= world.stop_ms;
}

static const hwloop_ops test_ops = {.now = test_now, .wait_until = test_wait_until, .complain = test_complain, .stopping = test_stopping};

static bool test_open(void *ctx, const char *path, ports_kfs_t *folder) {
    (void)ctx;
    *folder = hwfolder_open();
    return !world.folder_missing && strcmp(path, "out") == 0;
}

static void test_slow_append(void) {
    world.steady_ms += TEST_APPEND_MS;
}

static bool test_open_slow(void *ctx, const char *path, ports_kfs_t *folder) {
    bool opened = test_open(ctx, path, folder);
    hwfolder_slow(test_slow_append);
    return opened;
}

static void hwstore_test_begin(int64_t stop_ms) {
    memset(&world, 0, sizeof world);
    world.steady_ms = TEST_STARTED_MS;
    world.stop_ms = stop_ms;
    test_loop.ops = &test_ops;
    test_loop.reader.ops = &hwtree_ops;
    test_store.open_folder = test_open;
    hwtree_host();
}

static int hwstore_test_run(const char *machine, const char *groups) {
    const char *const words[TEST_WORDS] = {"hwmeter", "keep", machine, "out", groups};
    char *arguments[TEST_WORDS];
    for (size_t index = 0; index < TEST_WORDS; index++) {
        (void)snprintf(test_words[index], sizeof test_words[index], "%s", words[index]);
        arguments[index] = test_words[index];
    }
    return hwstore_main(TEST_WORDS, arguments, &test_loop, &test_store);
}

static void hwstore_test_stop(ctest_t *test) {
    hwstore_test_begin(20000);
    CHECK_EQ_I64(test, hwstore_test_run("box", "/work/box"), HWPRINT_DONE);
    CHECK_EQ_I64(test, hwfolder_count(HWNAME_SECONDS).lines, 11);
    CHECK_EQ_I64(test, hwfolder_count(HWNAME_MINUTES).lines, 3);
    CHECK(test, hwfolder_has(test_file));
    CHECK_EQ_STR(test, world.complaint, "");
}

static bool hwstore_test_next(const char **text) {
    const char *end = strchr(*text, '\n');
    bool read = end != NULL && hwline_read((core_str_t){*text, (size_t)(end - *text) + 1u}, &test_line);
    *text = end == NULL ? *text : end + 1;
    return read;
}

static void hwstore_test_slow_storage(ctest_t *test) {
    const char *text;
    int64_t at_ms = HWFOLDER_START_S * INT64_C(1000) + 8000;
    uint32_t late = 0;
    hwstore_test_begin(130000);
    test_store.open_folder = test_open_slow;
    CHECK_EQ_I64(test, hwstore_test_run("box", "/work/box"), HWPRINT_DONE);
    text = hwfolder_text(test_file);
    CHECK(test, !hwstore_test_next(&text));
    while (hwstore_test_next(&text)) {
        at_ms += test_line.span_ms;
        CHECK_EQ_I64(test, test_line.at_ms, at_ms);
        CHECK_EQ_I64(test, test_line.value[HWLINE_CPU_OURS], 1500);
        CHECK_EQ_I64(test, test_line.value[HWLINE_LOST], 0);
        CHECK(test, test_line.span_ms == 1000u || test_line.span_ms == 9000u);
        late += test_line.span_ms == 9000u ? 1u : 0u;
    }
    CHECK_EQ_I64(test, at_ms, HWFOLDER_START_S * INT64_C(1000) + 129000);
    CHECK_EQ_U64(test, late, 2);
    CHECK_EQ_I64(test, hwfolder_count(HWNAME_MINUTES).lost, 0);
}

static void hwstore_test_clock_fails(ctest_t *test) {
    hwstore_test_begin(20000);
    world.clock_fails = true;
    CHECK_EQ_I64(test, hwstore_test_run("box", "/work/box"), HWPRINT_BROKEN);
    CHECK_EQ_I64(test, hwfolder_count(HWNAME_SECONDS).lines, 11);
    CHECK(test, strstr(world.complaint, "clock") != NULL);
}

static void hwstore_test_refused(ctest_t *test) {
    hwstore_test_begin(20000);
    CHECK_EQ_I64(test, hwstore_main(4, NULL, &test_loop, &test_store), HWPRINT_REFUSED);
    CHECK(test, strstr(world.complaint, "usage: hwmeter print") != NULL);
    CHECK_EQ_I64(test, hwstore_test_run("Box", "/work/box"), HWPRINT_REFUSED);
    CHECK(test, strstr(world.complaint, "MACHINE") != NULL);
    CHECK_EQ_I64(test, hwstore_test_run("box", "work"), HWPRINT_REFUSED);
    CHECK(test, strstr(world.complaint, "a group is a path") != NULL);
    world.folder_missing = true;
    CHECK_EQ_I64(test, hwstore_test_run("box", "/work/box"), HWPRINT_REFUSED);
    CHECK(test, strstr(world.complaint, "OUT") != NULL);
}

static bool test_open_full(void *ctx, const char *path, ports_kfs_t *folder) {
    bool opened = test_open(ctx, path, folder);
    hwfolder_fault(SIMFS_FAULT_NO_SPACE, 0);
    return opened;
}

static void hwstore_test_last_lines(ctest_t *test) {
    hwstore_test_begin(20000);
    test_store.open_folder = test_open_full;
    CHECK_EQ_I64(test, hwstore_test_run("box", "/work/box"), HWPRINT_BROKEN);
    CHECK(test, strstr(world.complaint, "could not be written") != NULL);
}

static int hwstore_test_call(int count, const char *first, const char *second, const char *third) {
    static char extra[3][32];
    const char *const base[TEST_WORDS] = {"hwmeter", "keep", "box", "out", "/work/box"};
    char *arguments[TEST_WORDS + 3];
    for (size_t index = 0; index < TEST_WORDS; index++) {
        (void)snprintf(test_words[index], sizeof test_words[index], "%s", base[index]);
        arguments[index] = test_words[index];
    }
    (void)snprintf(extra[0], sizeof extra[0], "%s", first != NULL ? first : "");
    (void)snprintf(extra[1], sizeof extra[1], "%s", second != NULL ? second : "");
    (void)snprintf(extra[2], sizeof extra[2], "%s", third != NULL ? third : "");
    arguments[TEST_WORDS] = extra[0];
    arguments[TEST_WORDS + 1] = extra[1];
    arguments[TEST_WORDS + 2] = extra[2];
    return hwstore_main(count, arguments, &test_loop, &test_store);
}

static void hwstore_test_bad_days(ctest_t *test, int count, const char *first, const char *second) {
    hwstore_test_begin(20000);
    CHECK_EQ_I64(test, hwstore_test_call(count, first, second, NULL), HWPRINT_REFUSED);
    CHECK(test, strstr(world.complaint, "DAYS") != NULL);
}

static void hwstore_test_the_days_are_words(ctest_t *test) {
    hwstore_test_begin(20000);
    CHECK_EQ_I64(test, hwstore_test_call(7, "minutes=30", "seconds=3", NULL), HWPRINT_DONE);
    CHECK_EQ_I64(test, test_store.keep.days.day[HWNAME_SECONDS], 3);
    CHECK_EQ_I64(test, test_store.keep.days.day[HWNAME_MINUTES], 30);
    hwstore_test_begin(20000);
    CHECK_EQ_I64(test, hwstore_test_call(5, NULL, NULL, NULL), HWPRINT_DONE);
    CHECK_EQ_I64(test, test_store.keep.days.day[HWNAME_SECONDS], 14);
    CHECK_EQ_I64(test, test_store.keep.days.day[HWNAME_MINUTES], 731);
    hwstore_test_begin(20000);
    CHECK_EQ_I64(test, hwstore_test_call(6, "seconds=3650", NULL, NULL), HWPRINT_DONE);
    CHECK_EQ_I64(test, test_store.keep.days.day[HWNAME_SECONDS], 3650);
    hwstore_test_bad_days(test, 6, "seconds=0", NULL);
    hwstore_test_bad_days(test, 6, "seconds=3651", NULL);
    hwstore_test_bad_days(test, 6, "seconds=", NULL);
    hwstore_test_bad_days(test, 6, "seconds=x", NULL);
    hwstore_test_bad_days(test, 7, "seconds=3", "seconds=3");
    hwstore_test_begin(20000);
    hwtree_space("/first", (hwspace){1000, 400, {8, 0}});
    CHECK_EQ_I64(test, hwstore_test_call(7, "/first", "seconds=5", NULL), HWPRINT_DONE);
    CHECK_EQ_I64(test, test_store.keep.days.day[HWNAME_SECONDS], 5);
    hwstore_test_begin(20000);
    CHECK_EQ_I64(test, hwstore_test_call(7, "seconds=3", "/first", NULL), HWPRINT_REFUSED);
    CHECK(test, strstr(world.complaint, "FOLDER") != NULL);
}

CTEST_SUITE(
    "hwstore",
    {"stop", hwstore_test_stop},
    {"slow_storage", hwstore_test_slow_storage},
    {"clock_fails", hwstore_test_clock_fails},
    {"refused", hwstore_test_refused},
    {"last_lines", hwstore_test_last_lines},
    {"the_days_are_words", hwstore_test_the_days_are_words})
