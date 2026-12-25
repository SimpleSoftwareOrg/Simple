#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/lake/straywork/straystat.h"

enum { TEST_TEXT_MAX = 256 };

static const char test_line[] = "71 (cc1) R 70 71 70 0 -1 4194304 492 0 0 0 250 30 5 6 20 0 1 0 4711 18210816 1901 1844\n";
static char test_text[TEST_TEXT_MAX];

static bool straystat_test_read(const char *name, char state, const char *ticks, straystat *stat) {
    (void)snprintf(test_text, sizeof test_text, "71 (%s) %c 70 71 70 0 -1 4194304 492 0 0 0 %s 30 5 6 20 0 1 0 4711 18210816 1901 1844\n", name, state,
                   ticks);
    return straystat_read(core_str_from_cstr(test_text), stat);
}

static void straystat_test_same(ctest_t *test, const straystat *stat, const char *name) {
    CHECK(test, core_str_eq(stat->name, core_str_from_cstr(name)));
    CHECK_EQ_U64(test, stat->ticks, 280);
    CHECK_EQ_U64(test, stat->start, 4711);
    CHECK(test, !stat->ended);
}

static void t_a_line_of_the_kernel_is_read(ctest_t *test) {
    straystat stat;
    CHECK(test, straystat_read(core_str_from_cstr(test_line), &stat));
    straystat_test_same(test, &stat, "cc1");
}

static void t_a_name_may_hold_brackets(ctest_t *test) {
    static const char *const names[] = {"a) R 1 (b", "Web Content", "(sd-pam)", ""};
    for (size_t index = 0; index < sizeof names / sizeof names[0]; index++) {
        straystat stat = {.ended = true};
        CHECK(test, straystat_test_read(names[index], 'R', "250", &stat));
        straystat_test_same(test, &stat, names[index]);
    }
}

static void t_cut_and_strange_lines_are_refused(ctest_t *test) {
    straystat stat = {.start = 7};
    for (size_t length = 0; length + 1u < sizeof test_line; length++) {
        CHECK(test, !straystat_read((core_str_t){test_line, length}, &stat));
    }
    CHECK(test, !straystat_test_read("cc1", 'R', "-1", &stat));
    CHECK(test, !straystat_test_read("cc1", 'R', "9007199254740993", &stat));
    CHECK(test, !straystat_read(core_str_from_cstr("71 cc1 R 1 2\n"), &stat));
    CHECK(test, !straystat_read(core_str_from_cstr("71 )(\n\n\n\n\n"), &stat));
    CHECK_EQ_U64(test, stat.start, 7);
    CHECK(test, straystat_test_read("cc1", 'R', "9007199254740992", &stat));
    CHECK_EQ_U64(test, stat.ticks, STRAYSTAT_TICKS_MOST + 30u);
}

static void t_an_ended_process_is_known(ctest_t *test) {
    static const char states[] = "ZXRSDT";
    for (size_t index = 0; index + 1u < sizeof states; index++) {
        straystat stat;
        CHECK(test, straystat_test_read("cc1", states[index], "250", &stat));
        CHECK(test, stat.ended == (index < 2u));
    }
}

static void t_the_peak_is_read_with_tabs(ctest_t *test) {
    static const char *const wrong[] = {
        "Name:\tcc1\nVmRSS:\t1 kB\n", "Name:\tcc1\nVmHWM:\t    7548\nVmRSS:\t1 kB\n", "Name:\tcc1\nVmHWM:\t    75", "Name:\tcc1\nVmHWM:\t 7548 kB more\n", ""};
    uint64_t kib = 0;
    CHECK(test, straystat_peak(core_str_from_cstr("Name:\tcc1\nVmHWM:\t    7548 kB\nVmRSS:\t1 kB\n"), &kib));
    CHECK_EQ_U64(test, kib, 7548);
    for (size_t index = 0; index < sizeof wrong / sizeof wrong[0]; index++) {
        CHECK(test, !straystat_peak(core_str_from_cstr(wrong[index]), &kib));
    }
}

static void t_idle_time_is_no_work(ctest_t *test) {
    uint64_t ticks = 0;
    CHECK(test, straystat_busy(core_str_from_cstr("cpu  1 2 4 8 16 32 64 128 256 512\n"), &ticks));
    CHECK_EQ_U64(test, ticks, 231);
    CHECK(test, !straystat_busy(core_str_from_cstr("cpu0 1 2 4 8 16 32 64 128 256 512\n"), &ticks));
    CHECK(test, !straystat_busy(core_str_from_cstr("cpu  1 2 4 8 16 32 64 128 256 512"), &ticks));
    CHECK(test, !straystat_busy(core_str_from_cstr("cpu  9007199254740993 2 4 8 16 32 64 128 256 512\n"), &ticks));
}

CTEST_SUITE("straystat",
            {"a_line_of_the_kernel_is_read", t_a_line_of_the_kernel_is_read},
            {"a_name_may_hold_brackets", t_a_name_may_hold_brackets},
            {"cut_and_strange_lines_are_refused", t_cut_and_strange_lines_are_refused},
            {"an_ended_process_is_known", t_an_ended_process_is_known},
            {"the_peak_is_read_with_tabs", t_the_peak_is_read_with_tabs},
            {"idle_time_is_no_work", t_idle_time_is_no_work})
