#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/report/report.h"

static report_reader reader;
static char long_text[REPORT_BYTES_MAX + 2];
static report got;

static bool read_text(const char *text, report *into) {
    return report_read(&reader, (const unsigned char *)text, strlen(text), into);
}

static void t_the_example_is_read(ctest_t *test) {
    CHECK(test, read_text("{\"files_changed\":[\"a.c\"],\"checks\":[{\"command\":\"b2 build //core:core\",\"result\":\"passed\"},"
                          "{\"result\":\"failed\",\"command\":\"b2 test\"}],\"open_questions\":[\"why\",{\"a\":1}]}",
                          &got));
    CHECK_EQ_U64(test, got.checks, 2u);
    CHECK_EQ_U64(test, got.passed, 1u);
    CHECK_EQ_U64(test, got.failed, 1u);
    CHECK_EQ_U64(test, got.questions, 2u);
    CHECK_EQ_MEM(test, got.rows[0].command, got.rows[0].len, "b2 build //core:core", 20u);
    CHECK_EQ_U64(test, got.rows[1].result, REPORT_FAILED);
    CHECK_EQ_MEM(test, got.rows[1].command, got.rows[1].len, "b2 test", 7u);
}

static bool answers_are(const char *text, uint32_t met, uint32_t not_met, uint32_t not_checked) {
    if (!read_text(text, &got)) return false;
    return got.met == met && got.not_met == not_met && got.not_checked == not_checked;
}

static void t_the_done_when_answers_are_counted(ctest_t *test) {
    CHECK(test, answers_are("{\"done_when\":[{\"item\":\"One.\",\"answer\":\"met\"},{\"answer\":\"not met\"},"
                            "{\"answer\":\"not checked\"},{\"note\":\"n\",\"answer\":\"met\"}]}", 2u, 1u, 1u));
    CHECK(test, answers_are("{\"done_when\":[]}", 0u, 0u, 0u) && answers_are("{\"checks\":[]}", 0u, 0u, 0u));
}

static void t_an_odd_answer_counts_as_not_checked(ctest_t *test) {
    CHECK(test, answers_are("{\"done_when\":[{},{\"answer\":\"Met\"},{\"answer\":true},{\"answer\":{\"answer\":\"met\"}},"
                            "{\"answer\":\"met\",\"answer\":5}]}", 0u, 0u, 5u));
    CHECK(test, answers_are("{\"done_when\":[{\"answer\":\"met\"},[\"met\"],\"met\",null,{\"item\":\"met\"}]}", 1u, 0u, 4u));
    CHECK(test, answers_are("{\"done_when\":{\"a\":{\"answer\":\"met\"}}}", 0u, 0u, 0u));
    CHECK(test, answers_are("{\"done_when\":\"met\",\"checks\":[{\"answer\":\"met\"}]}", 0u, 0u, 0u));
    CHECK(test, !answers_are("{\"done_when\":[{\"answer\":\"met\"}]", 1u, 0u, 0u) && got.met == 0u);
}

static void t_the_done_when_answers_leave_the_checks_alone(ctest_t *test) {
    CHECK(test, read_text("{\"checks\":[{\"command\":\"b2 test\",\"result\":\"passed\"}],\"done_when\":[{\"item\":\"One.\","
                          "\"answer\":\"met\",\"note\":\"ran it\"},{\"command\":\"x\",\"result\":\"failed\"}],"
                          "\"open_questions\":[\"why\"]}",
                          &got));
    CHECK_EQ_U64(test, got.checks, 1u);
    CHECK_EQ_U64(test, got.passed, 1u);
    CHECK_EQ_U64(test, got.failed, 0u);
    CHECK_EQ_U64(test, got.questions, 1u);
}

static void t_unknown_and_missing_keys_are_empty(ctest_t *test) {
    CHECK(test, read_text("{\"other\":{\"checks\":[1]},\"verdict\":\"fine\"}", &got));
    CHECK_EQ_U64(test, got.checks, 0u);
    CHECK_EQ_U64(test, got.questions, 0u);
    CHECK(test, read_text("{\"checks\":[{}, \"text\", {\"result\":\"maybe\"}]}", &got));
    CHECK_EQ_U64(test, got.checks, 2u);
    CHECK_EQ_U64(test, got.rows[0].result, REPORT_OTHER);
    CHECK_EQ_U64(test, got.rows[1].result, REPORT_OTHER);
    CHECK_EQ_U64(test, got.rows[0].len, 0u);
}

static void t_the_ninth_check_is_only_counted(ctest_t *test) {
    size_t used = 0;
    const char one[] = "{\"result\":\"passed\"},";
    memcpy(long_text, "{\"checks\":[", 11u);
    for (used = 11u; used < 11u + 8u * (sizeof one - 1u); used += sizeof one - 1u) memcpy(long_text + used, one, sizeof one - 1u);
    memcpy(long_text + used, "{\"command\":\"nine\",\"result\":\"failed\"}]}", 39u);
    CHECK(test, read_text(long_text, &got));
    CHECK_EQ_U64(test, got.checks, 9u);
    CHECK_EQ_U64(test, got.passed, 8u);
    CHECK_EQ_U64(test, got.failed, 1u);
    CHECK_EQ_U64(test, got.rows[7].result, REPORT_PASSED);
}

static void t_hostile_command_bytes_become_marks(ctest_t *test) {
    CHECK(test, read_text("{\"checks\":[{\"command\":\"a`~@#\\n\\u0000\\u00e9b\"}]}", &got));
    CHECK_EQ_MEM(test, got.rows[0].command, got.rows[0].len, "a????????b", 10u);
    CHECK(test, read_text("{\"checks\":[{\"command\":\"0123456789012345678901234567890123456789012345678901234567890123456789\"}]}",
                          &got));
    CHECK_EQ_U64(test, got.rows[0].len, REPORT_COMMAND);
}

static void t_what_is_not_one_plain_object_is_refused(ctest_t *test) {
    static const char *const bad[] = {"", "[]", "1", "{\"checks\":{}}", "{\"checks\":\"x\"}", "{\"checks\":[", "{} {}",
                                      "{\"a\":[[[[1]]]]}", "{\"a\":\"\xc3\"}"};
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) {
        got.checks = 7u;
        CHECK(test, !read_text(bad[index], &got));
        CHECK_EQ_U64(test, got.checks, 0u);
    }
    CHECK(test, read_text("{\"a\":[[[1]]]}", &got));
}

static void t_the_size_is_bounded(ctest_t *test) {
    memset(long_text, ' ', sizeof long_text);
    memcpy(long_text, "{}", 2u);
    CHECK(test, report_read(&reader, (const unsigned char *)long_text, REPORT_BYTES_MAX, &got));
    CHECK(test, !report_read(&reader, (const unsigned char *)long_text, REPORT_BYTES_MAX + 1u, &got));
    CHECK(test, !report_read(&reader, NULL, 0u, &got));
}

static void t_the_line_says_what_the_agent_reports(ctest_t *test) {
    got = (report){.checks = 2u, .passed = 1u, .failed = 1u};
    char text[REPORT_LINE];
    const char want[] = "agent reports 2 checks: 1 passed, 1 failed; 0 open questions";
    size_t len = report_line(&got, text, sizeof text);
    CHECK_EQ_MEM(test, text, len, want, sizeof want - 1u);
    len = report_line(NULL, text, sizeof text);
    CHECK_EQ_MEM(test, text, len, "agent gave no report", 20u);
    got = (report){.checks = 99999u, .passed = 99999u, .failed = 99999u, .questions = 99999u};
    CHECK(test, report_line(&got, text, sizeof text) > 0u);
    CHECK_EQ_U64(test, report_line(&got, text, 20u), 0u);
    CHECK_EQ_U64(test, strlen(text), 0u);
}

CTEST_SUITE("report_read",
            {"the_example_is_read", t_the_example_is_read},
            {"the_done_when_answers_are_counted", t_the_done_when_answers_are_counted},
            {"an_odd_answer_counts_as_not_checked", t_an_odd_answer_counts_as_not_checked},
            {"the_done_when_answers_leave_the_checks_alone", t_the_done_when_answers_leave_the_checks_alone},
            {"unknown_and_missing_keys_are_empty", t_unknown_and_missing_keys_are_empty},
            {"the_ninth_check_is_only_counted", t_the_ninth_check_is_only_counted},
            {"hostile_command_bytes_become_marks", t_hostile_command_bytes_become_marks},
            {"what_is_not_one_plain_object_is_refused", t_what_is_not_one_plain_object_is_refused},
            {"the_size_is_bounded", t_the_size_is_bounded},
            {"the_line_says_what_the_agent_reports", t_the_line_says_what_the_agent_reports})
