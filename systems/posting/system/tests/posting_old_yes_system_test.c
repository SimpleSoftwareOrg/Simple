#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/tests/posting_approval_kit.h"

enum { OLD_YES_GOOGLE = 3, OLD_YES_CAN_BOTH = 3, OLD_YES_SOON = POSTING_BENCH_START_UTC + 50, OLD_YES_HASH = 65 };

static const char OLD_YES_LIVE[] = "{\"name\":\"accounts/100001/locations/200002/localPosts/live41\",\"state\":\"LIVE\"}";

static bool old_yes_write(ctest_t *test, const char *text) {
    char more[64];
    (void)snprintf(more, sizeof more, ",\"text\":\"%s\"", text);
    return approval_kit_post_tool(test, POSTING_TOOL_EDIT, more);
}

static void old_yes_read(ctest_t *test, char hash[OLD_YES_HASH]) {
    static const char label[] = "content_hash: ";
    const char *found;
    hash[0] = '\0';
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, ""));
    found = strstr(approval_kit_reply(), label);
    CHECK(test, found != NULL);
    if (found != NULL) (void)snprintf(hash, OLD_YES_HASH, "%.64s", found + sizeof label - 1u);
}

static bool old_yes_approve(ctest_t *test, const char *hash) {
    char more[96];
    (void)snprintf(more, sizeof more, ",\"content_hash\":\"%s\"", hash);
    return approval_kit_post_tool(test, POSTING_TOOL_APPROVE, more);
}

static uint32_t old_yes_approve_period(ctest_t *test, const char *hash) {
    const uint32_t before = approval_kit_count(EDITORIAL_POST_APPROVED);
    char args[256];
    (void)snprintf(args, sizeof args,
                   "{\"from_utc\":1,\"to_utc\":4102444800,\"items\":[{\"post_id\":\"100000000000000000000000000000%02x\",\"content_hash\":\"%s\"}]}",
                   APPROVAL_KIT_EVENT, hash);
    (void)approval_kit_tool(test, POSTING_TOOL_APPROVE_PERIOD, args);
    return approval_kit_count(EDITORIAL_POST_APPROVED) - before;
}

static void old_yes_away_and_back(ctest_t *test, char shown[OLD_YES_HASH]) {
    CHECK(test, old_yes_write(test, "Text one"));
    old_yes_read(test, shown);
    CHECK(test, old_yes_write(test, "Text two"));
    CHECK(test, old_yes_write(test, "Text one"));
}

static void old_yes_check(ctest_t *test, bool in_period) {
    char shown[OLD_YES_HASH];
    char again[OLD_YES_HASH];
    const uint32_t calls = approval_kit_calls();
    old_yes_away_and_back(test, shown);
    CHECK(test, !old_yes_approve(test, shown));
    CHECK_EQ_U64(test, old_yes_approve_period(test, shown), 0u);
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), calls);
    old_yes_read(test, again);
    CHECK(test, strcmp(shown, again) != 0);
    CHECK(test, in_period ? old_yes_approve_period(test, again) == 1u : old_yes_approve(test, again));
}

static void t_old_yes_does_not_count_for_a_text_that_came_back(ctest_t *test) {
    for (uint32_t in_period = 0; in_period < 2u; in_period++) {
        approval_kit_open(test, OLD_YES_GOOGLE, OLD_YES_CAN_BOTH);
        approval_kit_draft(test, OLD_YES_GOOGLE);
        old_yes_check(test, in_period != 0u);
    }
}

static void t_old_yes_sends_no_correction_of_a_live_message(ctest_t *test) {
    for (uint32_t in_period = 0; in_period < 2u; in_period++) {
        approval_kit_open(test, OLD_YES_GOOGLE, OLD_YES_CAN_BOTH);
        approval_kit_schedule(test, OLD_YES_GOOGLE, OLD_YES_SOON);
        approval_kit_run_to_call(test);
        approval_kit_answer(test, OLD_YES_LIVE);
        old_yes_check(test, in_period != 0u);
    }
}

static void t_old_yes_given_before_a_restart_still_sends(ctest_t *test) {
    uint32_t calls;
    approval_kit_open(test, OLD_YES_GOOGLE, OLD_YES_CAN_BOTH);
    approval_kit_schedule(test, OLD_YES_GOOGLE, OLD_YES_SOON);
    calls = approval_kit_calls();
    approval_kit_restart(test);
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), calls + 1u);
}

CTEST_SUITE("posting_old_yes", {"does_not_count_for_a_text_that_came_back", t_old_yes_does_not_count_for_a_text_that_came_back},
            {"sends_no_correction_of_a_live_message", t_old_yes_sends_no_correction_of_a_live_message},
            {"given_before_a_restart_still_sends", t_old_yes_given_before_a_restart_still_sends})
