#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/tests/posting_composed_kit.h"

enum { LATE_PLAN_BOT = 1, LATE_PLAN_FLAGS = 3, LATE_PLAN_DAY_S = 86400, LATE_PLAN_AFTER_S = 7300 };

static void late_plan_pass(ctest_t *test) {
    CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, LATE_PLAN_AFTER_S), EVSTEP_DONE);
}

static bool late_plan_in(ctest_t *test, int64_t ahead_s) {
    char more[64];
    (void)snprintf(more, sizeof more, ",\"due_utc\":%lld",
                   (long long)(POSTING_BENCH_START_UTC + LATE_PLAN_AFTER_S + ahead_s));
    return approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, more);
}

static void t_late_plan_no_first_post_after_the_start(ctest_t *test) {
    approval_kit_open(test, LATE_PLAN_BOT, LATE_PLAN_FLAGS);
    approval_kit_draft(test, LATE_PLAN_BOT);
    CHECK(test, approval_kit_approve(test));
    late_plan_pass(test);
    CHECK(test, !late_plan_in(test, 60) && approval_kit_says("already started on "));
    for (uint32_t round = 0; round < 3; round++) approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 0);
}

static void t_late_plan_a_later_start_opens_the_way(ctest_t *test) {
    approval_kit_open(test, LATE_PLAN_BOT, LATE_PLAN_FLAGS);
    approval_kit_draft(test, LATE_PLAN_BOT);
    CHECK(test, approval_kit_approve(test));
    late_plan_pass(test);
    CHECK(test, !late_plan_in(test, 60));
    approval_kit_event(test, APPROVAL_KIT_START + LATE_PLAN_DAY_S, 1);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Another invented evening.\""));
    CHECK(test, approval_kit_approve(test));
    CHECK(test, late_plan_in(test, 60));
    CHECK_EQ_U64(test, approval_kit_post()->state, EDITORIAL_POST_SCHEDULED_STATE);
}

static void t_late_plan_a_written_post_goes_after_its_own_time(ctest_t *test) {
    approval_kit_open(test, LATE_PLAN_BOT, LATE_PLAN_FLAGS);
    composed_kit_draft(test, LATE_PLAN_BOT);
    CHECK_EQ_I64(test, composed_kit_picture("https://media.example.test/poster.jpg"), EVSTEP_DONE);
    CHECK(test, approval_kit_approve(test));
    late_plan_pass(test);
    CHECK(test, late_plan_in(test, 1));
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
}

CTEST_SUITE("posting_late_plan_system",
            {"no_first_post_after_the_start", t_late_plan_no_first_post_after_the_start},
            {"a_later_start_opens_the_way", t_late_plan_a_later_start_opens_the_way},
            {"a_written_post_goes_after_its_own_time", t_late_plan_a_written_post_goes_after_its_own_time})
