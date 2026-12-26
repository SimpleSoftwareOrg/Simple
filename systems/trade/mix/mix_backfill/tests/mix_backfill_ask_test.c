#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/trade/mix/mix_backfill/tests/mix_backfill_bench.h"

static const char window_91[] = "{\"from_date\":\"2026-09-14\",\"to_date\":\"2026-12-13\"}";

static int64_t after_noon_us(void) {
    return backfill_noon_us("2026-12-14") + 3600000000;
}

static void refused_with(ctest_t *test, const char *args, const char *text) {
    backfill_answer answer;
    CHECK(test, backfill_reset());
    answer = backfill_ask(MIX_TOOL_BACKFILL, CALL_CALLER_PERSON, args, after_noon_us());
    CHECK_EQ_U64(test, answer.outputs, 1);
    CHECK(test, answer.replied);
    CHECK(test, answer.is_error);
    CHECK(test, !answer.wanted_sent);
    CHECK_EQ_STR(test, answer.text, text);
}

static void t_a_window_is_asked_and_said(ctest_t *test) {
    backfill_answer answer;
    CHECK(test, backfill_reset());
    answer = backfill_ask(MIX_TOOL_BACKFILL, CALL_CALLER_PERSON, window_91, after_noon_us());
    CHECK_EQ_U64(test, answer.outputs, 2);
    CHECK(test, answer.wanted_sent);
    CHECK_EQ_I64(test, answer.wanted.from_night, 20710);
    CHECK_EQ_I64(test, answer.wanted.to_night, 20800);
    CHECK(test, answer.replied);
    CHECK(test, !answer.is_error);
    CHECK_EQ_STR(test, answer.text,
                 "Asked to read the receipt lines of 2026-09-14 to 2026-12-13 (91 nights) again. It runs in the background, "
                 "one call every 6 s, never during an event; get_sales_status shows the progress.");
}

static void t_one_night_is_said_in_the_singular(ctest_t *test) {
    backfill_answer answer;
    CHECK(test, backfill_reset());
    answer = backfill_ask(MIX_TOOL_BACKFILL, CALL_CALLER_PERSON, "{\"from_date\":\"2026-12-13\",\"to_date\":\"2026-12-13\"}",
                          after_noon_us());
    CHECK(test, answer.wanted_sent);
    CHECK_EQ_I64(test, answer.wanted.from_night, answer.wanted.to_night);
    CHECK(test, strstr(answer.text, "2026-12-13 to 2026-12-13 (1 night) again.") != NULL);
}

static void t_92_nights_pass_and_93_are_refused(ctest_t *test) {
    backfill_answer answer;
    CHECK(test, backfill_reset());
    answer = backfill_ask(MIX_TOOL_BACKFILL, CALL_CALLER_PERSON, "{\"from_date\":\"2026-09-13\",\"to_date\":\"2026-12-13\"}",
                          after_noon_us());
    CHECK(test, answer.wanted_sent);
    CHECK_EQ_I64(test, answer.wanted.to_night - answer.wanted.from_night, 91);
    CHECK(test, strstr(answer.text, "(92 nights)") != NULL);
    refused_with(test, "{\"from_date\":\"2026-09-12\",\"to_date\":\"2026-12-13\"}", "Failed: from_date and to_date: at most 92 nights.");
}

static void t_a_bad_window_is_refused_without_a_request(ctest_t *test) {
    refused_with(test, "{\"from_date\":\"2026-12-13\",\"to_date\":\"2026-12-12\"}", "Failed: from_date: must not be after to_date.");
    refused_with(test, "{\"from_date\":\"2026-12-1\",\"to_date\":\"2026-12-12\"}", "Failed: from_date: give a night as YYYY-MM-DD.");
    refused_with(test, "{\"from_date\":\"2026-12-01\",\"to_date\":\"12/12/2026\"}", "Failed: to_date: give a night as YYYY-MM-DD.");
    refused_with(test, "{\"to_date\":\"2026-12-12\"}", "Failed: from_date: required.");
    refused_with(test, "{\"from_date\":\"2026-12-12\"}", "Failed: to_date: required.");
    refused_with(test, "{\"from_date\":\"2026-12-12\",\"to_date\":\"2026-12-12\",\"till\":\"bar\"}", "Failed: unknown argument: till.");
    refused_with(test, "[1]", "Failed: the arguments are not a JSON object.");
}

static void t_nights_outside_the_century_are_refused(ctest_t *test) {
    backfill_answer answer;
    refused_with(test, "{\"from_date\":\"1999-12-31\",\"to_date\":\"2000-01-01\"}", "Failed: from_date: give a night as YYYY-MM-DD.");
    CHECK(test, backfill_reset());
    answer = backfill_ask(MIX_TOOL_BACKFILL, CALL_CALLER_PERSON, "{\"from_date\":\"2000-01-01\",\"to_date\":\"2000-01-02\"}",
                          after_noon_us());
    CHECK(test, answer.wanted_sent);
    CHECK_EQ_I64(test, answer.wanted.from_night, 10957);
}

static void t_the_running_night_is_refused(ctest_t *test) {
    backfill_answer answer;
    refused_with(test, "{\"from_date\":\"2026-12-13\",\"to_date\":\"2026-12-14\"}", "Failed: to_date: that night is not over yet.");
    CHECK(test, backfill_reset());
    answer = backfill_ask(MIX_TOOL_BACKFILL, CALL_CALLER_PERSON, "{\"from_date\":\"2026-12-12\",\"to_date\":\"2026-12-13\"}",
                          backfill_noon_us("2026-12-14") - 1000000);
    CHECK(test, !answer.wanted_sent);
    CHECK_EQ_STR(test, answer.text, "Failed: to_date: that night is not over yet.");
    CHECK(test, backfill_reset());
    answer = backfill_ask(MIX_TOOL_BACKFILL, CALL_CALLER_PERSON, "{\"from_date\":\"2026-12-12\",\"to_date\":\"2026-12-13\"}",
                          backfill_noon_us("2026-12-14"));
    CHECK(test, answer.wanted_sent);
}

static void t_only_a_person_may_ask(ctest_t *test) {
    static const uint8_t callers[] = {0, CALL_CALLER_READER, CALL_CALLER_LOGGED, 4};
    for (uint32_t index = 0; index < sizeof callers; index++) {
        backfill_answer answer;
        CHECK(test, backfill_reset());
        answer = backfill_ask(MIX_TOOL_BACKFILL, callers[index], window_91, after_noon_us());
        CHECK_EQ_U64(test, answer.outputs, 1);
        CHECK(test, answer.is_error);
        CHECK_EQ_STR(test, answer.text, "Failed: only a person may ask for a backfill.");
    }
}

static void t_an_unknown_time_or_long_arguments_are_refused(ctest_t *test) {
    static char long_args[1100];
    backfill_answer answer;
    CHECK(test, backfill_reset());
    answer = backfill_ask(MIX_TOOL_BACKFILL, CALL_CALLER_PERSON, window_91, INT64_MIN);
    CHECK(test, !answer.wanted_sent);
    CHECK_EQ_STR(test, answer.text, "Failed: the time is not known.");
    memset(long_args, ' ', sizeof long_args - 1);
    memcpy(long_args + 1024 - sizeof window_91 + 1, window_91, sizeof window_91);
    CHECK(test, backfill_reset());
    answer = backfill_ask(MIX_TOOL_BACKFILL, CALL_CALLER_PERSON, long_args, after_noon_us());
    CHECK(test, answer.wanted_sent);
    memcpy(long_args + 1025 - sizeof window_91 + 1, window_91, sizeof window_91);
    CHECK(test, backfill_reset());
    answer = backfill_ask(MIX_TOOL_BACKFILL, CALL_CALLER_PERSON, long_args, after_noon_us());
    CHECK_EQ_STR(test, answer.text, "Failed: the arguments are too long.");
}

static void t_other_tools_are_not_answered_here(ctest_t *test) {
    for (uint16_t tool = MIX_TOOL_STATUS; tool <= MIX_TOOL_COUNT; tool++) {
        backfill_answer answer;
        if (tool == MIX_TOOL_BACKFILL) continue;
        CHECK(test, backfill_reset());
        answer = backfill_ask(tool, CALL_CALLER_PERSON, window_91, after_noon_us());
        CHECK_EQ_U64(test, answer.outputs, 0);
    }
}

static void t_the_old_date_names_are_still_read(ctest_t *test) {
    backfill_answer answer;
    CHECK(test, backfill_reset());
    answer = backfill_ask(MIX_TOOL_BACKFILL, CALL_CALLER_PERSON, "{\"from\":\"2026-12-13\",\"to\":\"2026-12-13\"}", after_noon_us());
    CHECK(test, answer.wanted_sent);
    CHECK(test, strstr(answer.text, "2026-12-13 to 2026-12-13 (1 night) again.") != NULL);
    refused_with(test, "{\"from_date\":\"2026-12-13\",\"from\":\"2026-12-13\"}", "Failed: give from_date or from, not both");
    refused_with(test, "{\"from_date\":\"2026-12-13\",\"to_date\":\"2026-12-13\",\"to\":\"2026-12-13\"}",
                 "Failed: give to_date or to, not both");
}

CTEST_SUITE("mix_backfill_ask", {"a_window_is_asked_and_said", t_a_window_is_asked_and_said},
            {"one_night_is_said_in_the_singular", t_one_night_is_said_in_the_singular},
            {"92_nights_pass_and_93_are_refused", t_92_nights_pass_and_93_are_refused},
            {"a_bad_window_is_refused_without_a_request", t_a_bad_window_is_refused_without_a_request},
            {"nights_outside_the_century_are_refused", t_nights_outside_the_century_are_refused},
            {"the_running_night_is_refused", t_the_running_night_is_refused},
            {"only_a_person_may_ask", t_only_a_person_may_ask},
            {"an_unknown_time_or_long_arguments_are_refused", t_an_unknown_time_or_long_arguments_are_refused},
            {"other_tools_are_not_answered_here", t_other_tools_are_not_answered_here},
            {"the_old_date_names_are_still_read", t_the_old_date_names_are_still_read})
