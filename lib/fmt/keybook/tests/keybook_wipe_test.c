#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/keybook/tests/keybook_bench.h"

static const uint8_t salt[32] = {1};

static keybook_rc fill(const char *name, char letter, size_t len) {
    keybook_by by = keybook_bench_by(7, 1000);
    return keybook_set(keybook_bench_book(), core_str_from_cstr(name), keybook_bench_run(letter, len), &by);
}

static void open_two(ctest_t *test) {
    CHECK_EQ_I64(test, keybook_new(keybook_bench_book(), salt), KEYBOOK_OK);
    CHECK_EQ_I64(test, fill("DEMO_TOKEN", 'k', 1024), KEYBOOK_OK);
    CHECK_EQ_I64(test, fill("DEMO_TOKEN", 'w', 900), KEYBOOK_OK);
}

static void t_a_replaced_previous_value_leaves_no_trace(ctest_t *test) {
    open_two(test);
    CHECK(test, keybook_bench_traces(keybook_bench_book(), 'k'));
    CHECK_EQ_I64(test, fill("DEMO_TOKEN", 'z', 20), KEYBOOK_OK);
    CHECK(test, !keybook_bench_traces(keybook_bench_book(), 'k'));
    CHECK_EQ_I64(test, fill("DEMO_TOKEN", 'q', 16), KEYBOOK_OK);
    CHECK(test, !keybook_bench_traces(keybook_bench_book(), 'w'));
}

static void t_back_keeps_no_third_copy(ctest_t *test) {
    open_two(test);
    CHECK_EQ_I64(test, keybook_bench_back("DEMO_TOKEN"), KEYBOOK_OK);
    CHECK_EQ_I64(test, fill("DEMO_TOKEN", 'z', 20), KEYBOOK_OK);
    CHECK(test, !keybook_bench_traces(keybook_bench_book(), 'w'));
    CHECK(test, keybook_bench_traces(keybook_bench_book(), 'k'));
}

static void t_remove_wipes_both_values(ctest_t *test) {
    open_two(test);
    CHECK_EQ_I64(test, keybook_bench_remove("DEMO_TOKEN"), KEYBOOK_OK);
    CHECK(test, !keybook_bench_traces(keybook_bench_book(), 'k'));
    CHECK(test, !keybook_bench_traces(keybook_bench_book(), 'w'));
}

static void t_wipe_and_new_leave_nothing(ctest_t *test) {
    open_two(test);
    keybook_wipe(keybook_bench_book());
    CHECK(test, keybook_bench_blank(keybook_bench_book()));
    open_two(test);
    CHECK_EQ_I64(test, keybook_new(keybook_bench_book(), salt), KEYBOOK_OK);
    CHECK(test, !keybook_bench_traces(keybook_bench_book(), 'k'));
    CHECK(test, !keybook_bench_traces(keybook_bench_book(), 'w'));
    keybook_wipe(NULL);
}

static void t_a_refused_read_leaves_an_empty_book(ctest_t *test) {
    open_two(test);
    CHECK_EQ_I64(test, keybook_bench_save(), KEYBOOK_OK);
    uint8_t *file = keybook_bench_file();
    CHECK_EQ_I64(test, keybook_read(keybook_bench_book(), file, KEYBOOK_FILE_BYTES - 1), KEYBOOK_BAD_SIZE);
    CHECK(test, keybook_bench_blank(keybook_bench_book()));
    open_two(test);
    CHECK_EQ_I64(test, keybook_read(keybook_bench_book(), NULL, KEYBOOK_FILE_BYTES), KEYBOOK_BAD_ARG);
    CHECK(test, keybook_bench_blank(keybook_bench_book()));
    file[12] = 2;
    keybook_bench_reseal(file);
    CHECK_EQ_I64(test, keybook_read(keybook_bench_book(), file, KEYBOOK_FILE_BYTES), KEYBOOK_BAD_ROW);
    CHECK(test, keybook_bench_blank(keybook_bench_book()));
}

CTEST_SUITE("keybook_wipe",
    {"a_replaced_previous_value_leaves_no_trace", t_a_replaced_previous_value_leaves_no_trace},
    {"back_keeps_no_third_copy", t_back_keeps_no_third_copy},
    {"remove_wipes_both_values", t_remove_wipes_both_values},
    {"wipe_and_new_leave_nothing", t_wipe_and_new_leave_nothing},
    {"a_refused_read_leaves_an_empty_book", t_a_refused_read_leaves_an_empty_book})
