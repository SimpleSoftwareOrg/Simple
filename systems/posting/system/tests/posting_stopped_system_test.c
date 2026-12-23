#include <stdio.h>
#include <string.h>

#include "systems/posting/system/tests/posting_approval_kit.h"

enum { STOPPED_GOOGLE = 3, STOPPED_LATER = POSTING_BENCH_START_UTC + 5000, STOPPED_WAYS = 2, STOPPED_LOOKS = 5, STOPPED_PUBLISHED = 1,
       STOPPED_CANCELLED = 3 };

typedef struct stopped_way {
    uint8_t status;
    const char *reason;
    const char *shown;
} stopped_way;

static const stopped_way stopped_ways[STOPPED_WAYS] = {
    {4, "its event was hidden in the calendar after a person had approved it, so Simple stopped this post.",
     "not sent: the event was hidden in the calendar after the approval. To post it after all, call edit, then approve, then schedule."},
    {2, "its event was set to completed in the calendar after a person had approved it, so Simple stopped this post.",
     "not sent: the event was set to completed in the calendar after the approval. To post it after all, call edit, then approve, then schedule."}};

static bool stopped_alert(ctest_t *test, const stopped_way *way) {
    approval_kit_run_to_call(test);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    return approval_kit_says(" kind=approval_lost ") && approval_kit_says(way->reason);
}

static void stopped_is_silent(ctest_t *test) {
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says("alerts: 0 "));
}

static void stopped_open(ctest_t *test, const stopped_way *way) {
    approval_kit_open(test, STOPPED_GOOGLE, 0);
    approval_kit_schedule(test, STOPPED_GOOGLE, STOPPED_LATER);
    approval_kit_event(test, APPROVAL_KIT_START, way->status);
    CHECK(test, stopped_alert(test, way));
}

static void stopped_time_passes(ctest_t *test) {
    for (uint32_t look = 0; look < STOPPED_LOOKS; look++) approval_kit_run_to_call(test);
}

static void stopped_is_shown(ctest_t *test, const stopped_way *way) {
    CHECK(test, stopped_alert(test, way) && approval_kit_says(" action=edit "));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, "") && approval_kit_says(way->shown));
    CHECK(test, !approval_kit_says("nobody has approved"));
}

static void t_it_is_told_until_a_person_approves_again(ctest_t *test) {
    for (uint32_t index = 0; index < STOPPED_WAYS; index++) {
        const stopped_way *way = &stopped_ways[index];
        stopped_open(test, way);
        approval_kit_event(test, APPROVAL_KIT_START, STOPPED_PUBLISHED);
        stopped_is_shown(test, way);
        approval_kit_restart(test);
        CHECK(test, stopped_alert(test, way));
        CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Second text\"") && approval_kit_approve(test));
        CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
        stopped_is_silent(test);
        approval_kit_run_to_call(test);
        CHECK_EQ_U64(test, approval_kit_calls(), 1);
    }
}

static void t_it_never_goes_out_by_itself(ctest_t *test) {
    for (uint32_t index = 0; index < STOPPED_WAYS; index++) {
        stopped_open(test, &stopped_ways[index]);
        approval_kit_event(test, APPROVAL_KIT_START, STOPPED_PUBLISHED);
        stopped_time_passes(test);
        CHECK_EQ_U64(test, approval_kit_calls(), 0);
        CHECK(test, stopped_alert(test, &stopped_ways[index]));
    }
}

static void t_a_person_gives_it_up(ctest_t *test) {
    for (uint32_t index = 0; index < 2u * STOPPED_WAYS; index++) {
        stopped_open(test, &stopped_ways[index % STOPPED_WAYS]);
        if (index >= STOPPED_WAYS) approval_kit_event(test, APPROVAL_KIT_START, STOPPED_PUBLISHED);
        CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
        approval_kit_run_to_call(test);
        stopped_is_silent(test);
        CHECK_EQ_U64(test, approval_kit_calls(), 0);
    }
}

static void t_a_cancelled_or_removed_event_ends_it(ctest_t *test) {
    for (uint32_t index = 0; index < 2u * STOPPED_WAYS; index++) {
        stopped_open(test, &stopped_ways[index % STOPPED_WAYS]);
        if (index < STOPPED_WAYS) approval_kit_event(test, APPROVAL_KIT_START, STOPPED_CANCELLED);
        else approval_kit_remove_event(test);
        approval_kit_run_to_call(test);
        stopped_is_silent(test);
        CHECK_EQ_U64(test, approval_kit_post()->state, EDITORIAL_POST_WITHDRAWN_STATE);
    }
}

CTEST_SUITE("posting_stopped_system",
            {"it_is_told_until_a_person_approves_again", t_it_is_told_until_a_person_approves_again},
            {"it_never_goes_out_by_itself", t_it_never_goes_out_by_itself},
            {"a_person_gives_it_up", t_a_person_gives_it_up},
            {"a_cancelled_or_removed_event_ends_it", t_a_cancelled_or_removed_event_ends_it})
