#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/lake/usage/windows/usage_windows.h"

static usage_windows windows;
static char written[2048];
static size_t written_length;
static size_t written_limit;

static bool collect(void *context, const char *text, size_t length) {
    (void)context;
    if (length > written_limit - written_length) return false;
    memcpy(written + written_length, text, length);
    written_length += length;
    written[written_length] = '\0';
    return true;
}

static usage_windows_rc run(const char *const *lines, uint32_t count, int64_t now_ms) {
    usage_windows_rc result = USAGE_WINDOWS_OK;
    uint32_t index;
    written_length = 0;
    written[0] = '\0';
    usage_windows_start(&windows, now_ms, collect, NULL);
    for (index = 0; index < count && result == USAGE_WINDOWS_OK; index++) {
        result = usage_windows_line(&windows, core_str_from_cstr(lines[index]));
    }
    return result == USAGE_WINDOWS_OK ? usage_windows_end(&windows) : result;
}

static void t_each_window_gives_one_row(ctest_t *test) {
    static const char *const lines[] = {
        "amber\t\tfive_hour\t1000000\t100000\t\t0\thistory",   "amber\t\tfive_hour\t8200000\t300000\t\t0\thistory",
        "amber\t\tseven_day\t0\t\t604800000\t0\tconfiguration", "amber\t\tseven_day\t8200000\t1000000\t\t0\thistory",
        "birch\t\tfive_hour\t8200000\t0\t\t0\thistory"};
    written_limit = sizeof written - 1;
    CHECK_EQ_U64(test, run(lines, 5, 8200000), USAGE_WINDOWS_OK);
    CHECK_EQ_STR(test, written,
                 "amber\tfive_hour\t300000\t\t\t100000\t32200000\t34726315\tunknown-reset\t8200000\n"
                 "amber\tseven_day\t1000000\t604800000\t0\t\t\t\tempty\t8200000\n"
                 "birch\tfive_hour\t0\t\t\t\t\t\tno-rate\t8200000\n");
}

static void t_a_window_has_no_memory_of_the_one_before(ctest_t *test) {
    static const char *const lines[] = {"amber\t\tseven_day\t5\t\t604800000\t1\ttranscript", "birch\t\tseven_day\t1\t500000\t\t0\thistory"};
    written_limit = sizeof written - 1;
    CHECK_EQ_U64(test, run(lines, 2, 10), USAGE_WINDOWS_OK);
    CHECK_EQ_STR(test, written, "amber\tseven_day\t\t604800000\t0\t\t\t\tempty\t\nbirch\tseven_day\t500000\t\t\t\t\t\tno-rate\t1\n");
}

static void t_an_inferred_reset_is_marked(ctest_t *test) {
    static const char *const lines[] = {"amber\t\tseven_day\t0\t\t0\t0\tconfiguration"};
    written_limit = sizeof written - 1;
    CHECK_EQ_U64(test, run(lines, 1, 1296000000), USAGE_WINDOWS_OK);
    CHECK_EQ_STR(test, written, "amber\tseven_day\t\t1814400000\t1\t\t\t\tno-rate\t\n");
}

static void t_unsorted_lines_are_refused(ctest_t *test) {
    static const char *const accounts[] = {"birch\t\tfive_hour\t1\t1\t\t0\t", "amber\t\tfive_hour\t1\t1\t\t0\t"};
    static const char *const names[] = {"amber\t\tseven_day\t1\t1\t\t0\t", "amber\t\tfive_hour\t1\t1\t\t0\t"};
    static const char *const times[] = {"amber\t\tfive_hour\t2\t1\t\t0\t", "amber\t\tfive_hour\t1\t1\t\t0\t"};
    static const char *const again[] = {"amber\t\tfive_hour\t1\t1\t\t0\t", "birch\t\tfive_hour\t1\t1\t\t0\t", "amber\t\tfive_hour\t2\t1\t\t0\t"};
    written_limit = sizeof written - 1;
    CHECK_EQ_U64(test, run(accounts, 2, 5), USAGE_WINDOWS_INPUT);
    CHECK_EQ_U64(test, run(names, 2, 5), USAGE_WINDOWS_INPUT);
    CHECK_EQ_U64(test, run(times, 2, 5), USAGE_WINDOWS_INPUT);
    CHECK_EQ_U64(test, run(again, 3, 5), USAGE_WINDOWS_INPUT);
}

static void t_of_two_samples_at_one_time_the_first_counts(ctest_t *test) {
    static const char *const lines[] = {"amber\t\tfive_hour\t1\t20\t\t0\t", "amber\t\tfive_hour\t1\t30\t\t0\t"};
    written_limit = sizeof written - 1;
    CHECK_EQ_U64(test, run(lines, 2, 1), USAGE_WINDOWS_OK);
    CHECK_EQ_STR(test, written, "amber\tfive_hour\t20\t\t\t\t\t\tno-rate\t1\n");
}

static void t_a_bad_line_is_refused_and_no_line_is_fine(ctest_t *test) {
    static const char *const lines[] = {"amber\t\tfive_hour\t1\t-1\t\t0\t"};
    written_limit = sizeof written - 1;
    CHECK_EQ_U64(test, run(lines, 1, 1), USAGE_WINDOWS_INPUT);
    CHECK_EQ_U64(test, run(lines, 0, 1), USAGE_WINDOWS_OK);
    CHECK_EQ_U64(test, written_length, 0);
}

static void t_a_failing_output_is_told(ctest_t *test) {
    static const char *const lines[] = {"amber\t\tfive_hour\t1\t20\t\t0\t", "birch\t\tfive_hour\t1\t30\t\t0\t"};
    written_limit = 5;
    CHECK_EQ_U64(test, run(lines, 2, 1), USAGE_WINDOWS_OUTPUT);
    CHECK_EQ_U64(test, run(lines, 1, 1), USAGE_WINDOWS_OUTPUT);
}

static core_str_t line_with(const char *account, const char *name, const char *tail) {
    static char text[USAGE_LIMIT_LINE_BYTES + 1];
    core_buf_t line;
    if (!core_buf_init(&line, text, sizeof text)) return core_str_from_cstr("");
    core_buf_put_str(&line, core_str_from_cstr(account));
    core_buf_put_str(&line, core_str_from_cstr("\t\t"));
    core_buf_put_str(&line, core_str_from_cstr(name));
    core_buf_put_str(&line, core_str_from_cstr(tail));
    return core_buf_str(&line);
}

static void t_a_row_with_the_longest_names_and_times_fits(ctest_t *test) {
    static const char tail[] = "\t999999\t9223372036854775807\t0\t1999998\t9223372036001800001\t9223372036001800001\tempties\t9223372036001800000\n";
    char account[USAGE_ACCOUNT_BYTES + 1];
    char name[USAGE_TEXT_BYTES + 1];
    memset(account, 'a', sizeof account);
    memset(name, 'w', sizeof name);
    account[USAGE_ACCOUNT_BYTES] = '\0';
    name[USAGE_TEXT_BYTES] = '\0';
    written_length = 0;
    written_limit = sizeof written - 1;
    usage_windows_start(&windows, 9223372036001800000, collect, NULL);
    CHECK_EQ_U64(test, usage_windows_line(&windows, line_with(account, name, "\t9223372036000000000\t0\t9223372036854775807\t0\t")), 0);
    CHECK_EQ_U64(test, usage_windows_line(&windows, line_with(account, name, "\t9223372036001800000\t999999\t\t0\t")), 0);
    CHECK_EQ_U64(test, usage_windows_end(&windows), USAGE_WINDOWS_OK);
    CHECK_EQ_STR(test, written + USAGE_ACCOUNT_BYTES + 1 + USAGE_TEXT_BYTES, tail);
}

CTEST_SUITE("usage_windows", {"each_window_gives_one_row", t_each_window_gives_one_row},
            {"a_window_has_no_memory_of_the_one_before", t_a_window_has_no_memory_of_the_one_before},
            {"an_inferred_reset_is_marked", t_an_inferred_reset_is_marked},
            {"unsorted_lines_are_refused", t_unsorted_lines_are_refused},
            {"of_two_samples_at_one_time_the_first_counts", t_of_two_samples_at_one_time_the_first_counts},
            {"a_bad_line_is_refused_and_no_line_is_fine", t_a_bad_line_is_refused_and_no_line_is_fine},
            {"a_failing_output_is_told", t_a_failing_output_is_told},
            {"a_row_with_the_longest_names_and_times_fits", t_a_row_with_the_longest_names_and_times_fits})
