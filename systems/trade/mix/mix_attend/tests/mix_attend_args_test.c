#include <string.h>

#include "ctest/ctest.h"
#include "systems/trade/mix/mix_attend/tests/mix_attend_bench.h"

typedef struct view_refusal {
    uint16_t tool;
    const char *args;
    const char *text;
} view_refusal;

static const view_refusal refusals[] = {
    {MIX_TOOL_ATTENDANCE, "{}", "Failed: date: required."},
    {MIX_TOOL_ATTENDANCE, "{\"date\":\"9 Jan\"}", "Failed: date: give a night as YYYY-MM-DD."},
    {MIX_TOOL_ATTENDANCE, "{\"date\":\"1999-12-31\"}", "Failed: date: give a night as YYYY-MM-DD."},
    {MIX_TOOL_ATTENDANCE, "{\"date\":\"2026-01-09\",\"hour\":24}", "Failed: hour: give a whole number from 0 to 23."},
    {MIX_TOOL_ATTENDANCE, "{\"date\":\"2026-01-09\",\"hour\":\"23\"}", "Failed: hour: give a whole number from 0 to 23."},
    {MIX_TOOL_ATTENDANCE, "{\"date\":\"2026-01-09\",\"till\":2}", "Failed: unknown argument: till."},
    {MIX_TOOL_ATTENDANCE, "[1]", "Failed: the arguments are not a JSON object."},
    {MIX_TOOL_NIGHTS, "{\"to_date\":\"2026-01-09\"}", "Failed: from_date: required."},
    {MIX_TOOL_NIGHTS, "{\"from_date\":\"2026-01-09\"}", "Failed: to_date: required."},
    {MIX_TOOL_NIGHTS, "{\"from_date\":\"2026-01-09\",\"to_date\":\"soon\"}", "Failed: to_date: give a night as YYYY-MM-DD."},
    {MIX_TOOL_NIGHTS, "{\"from_date\":\"2026-01-10\",\"to_date\":\"2026-01-09\"}", "Failed: from_date: must not be after to_date."},
    {MIX_TOOL_NIGHTS, "{\"date\":\"2026-01-09\"}", "Failed: unknown argument: date."},
    {MIX_TOOL_NIGHTS, "{\"from_date\":\"2026-01-09\",\"to_date\":\"2026-01-09\",\"hour\":1}", "Failed: unknown argument: hour."},
};

static void t_each_refusal_has_its_text(ctest_t *test) {
    static const char entry_word[] = "\xd0\x92\xd1\x85\xd0\xbe\xd0\xb4";
    for (uint32_t index = 0; index < sizeof refusals / sizeof refusals[0]; index++) {
        attend_answer answer;
        CHECK(test, attend_reset(attend_night(entry_word)));
        answer = attend_ask(refusals[index].tool, CALL_CALLER_PERSON, refusals[index].args);
        CHECK_EQ_U64(test, answer.outputs, 1);
        CHECK(test, answer.is_error);
        CHECK_EQ_STR(test, answer.text, refusals[index].text);
    }
}

static void t_other_tools_are_not_answered_here(ctest_t *test) {
    CHECK(test, attend_reset(attend_menu("x")));
    for (uint16_t tool = MIX_TOOL_STATUS; tool < MIX_TOOL_COUNT; tool++) {
        attend_answer answer;
        if ((tool >= MIX_TOOL_ATTENDANCE && tool <= MIX_TOOL_ENTRIES) || tool == MIX_TOOL_SET_FREE) continue;
        if (tool == MIX_TOOL_SET_SCHEME || tool == MIX_TOOL_SCHEMES) continue;
        answer = attend_ask(tool, CALL_CALLER_PERSON, "{\"date\":\"2026-01-09\"}");
        CHECK_EQ_U64(test, answer.outputs, 0);
    }
    CHECK_EQ_U64(test, attend_ask_scheme(MIX_TOOL_SET_FREE, CALL_CALLER_PERSON, "{\"date\":\"2026-01-09\",\"people\":1}").outputs, 0);
}

static void t_a_reader_and_a_logged_caller_may_read(ctest_t *test) {
    static const uint8_t callers[] = {CALL_CALLER_READER, CALL_CALLER_LOGGED};
    CHECK(test, attend_reset(attend_menu("x")));
    for (uint32_t index = 0; index < sizeof callers; index++) {
        attend_answer answer = attend_ask(MIX_TOOL_NIGHTS, callers[index], "{\"from_date\":\"2026-01-09\",\"to_date\":\"2026-01-10\"}");
        CHECK(test, !answer.is_error);
        CHECK(test, strstr(answer.text, "No sales.\n") != NULL);
    }
}

static void t_a_worker_is_refused(ctest_t *test) {
    static const char nights[] = "{\"from_date\":\"2026-01-09\",\"to_date\":\"2026-01-10\"}";
    CHECK(test, attend_reset(attend_menu("x")));
    for (uint8_t caller = 4; caller <= 5; caller++) {
        attend_answer answer = attend_ask(MIX_TOOL_NIGHTS, caller, nights);
        CHECK(test, answer.replied && answer.is_error);
        CHECK_EQ_STR(test, answer.text, "Failed: the attendance views are not available.");
    }
}

CTEST_SUITE("mix_attend_args", {"each_refusal_has_its_text", t_each_refusal_has_its_text},
            {"other_tools_are_not_answered_here", t_other_tools_are_not_answered_here},
            {"a_reader_and_a_logged_caller_may_read", t_a_reader_and_a_logged_caller_may_read},
            {"a_worker_is_refused", t_a_worker_is_refused})
