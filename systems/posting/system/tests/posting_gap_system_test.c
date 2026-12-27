#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/tests/posting_place_kit.h"

enum { GAP_PERIOD_ARGS = 320 };

static const char GAP_REFUSED[] = "Refused: the event or a setting changed after this draft was written; in a few seconds call show again and "
                                  "approve the new text.";
static const char GAP_SOON[] = "drafts_soon count=1 action=none (written or written anew in the next seconds; then ask again)\n";

static evstep_rc gap_tick(void) {
    return e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, 1u);
}

static void gap_form(ctest_t *test) {
    const editorial_route_form_set form = {.route_id = 1u, .channel = 1u, .enabled = 1u, .parts = EDITORIAL_FORM_PART_DATE};
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_ROUTE_FORM_SET, &form, sizeof form), EVSTEP_DONE);
}

static void gap_open(ctest_t *test) {
    const editorial_route_set rule = place_kit_rule(1u, 0u);
    approval_kit_open(test, 1u, 0u);
    CHECK_EQ_I64(test, e2e_plain_rule(approval_kit_bench(), 1u, 0u), EVSTEP_DONE);
    place_kit_ids(test, 0u, PLACE_KIT_MAIN);
    place_kit_event(test, 1u, 0u, 0u);
    place_kit_drafting_on(test, 1u);
    place_kit_route(test, &rule);
}

static bool gap_says(ctest_t *test, uint16_t tool, const char *words) {
    CHECK(test, approval_kit_tool(test, tool, "{}"));
    return approval_kit_says(words);
}

static void t_a_first_route_writes_nothing_itself_and_waiting_says_so(ctest_t *test) {
    gap_open(test);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_POST_DRAFTED), 0u);
    CHECK(test, gap_says(test, POSTING_TOOL_WAITING, "waiting: 0\n") && approval_kit_says(GAP_SOON));
    CHECK(test, gap_says(test, POSTING_TOOL_WAITING_ALL, GAP_SOON));
    CHECK_EQ_I64(test, gap_tick(), EVSTEP_DONE);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_POST_DRAFTED), 1u);
    CHECK(test, gap_says(test, POSTING_TOOL_WAITING, "waiting: 1\n") && !approval_kit_says("drafts_soon"));
    CHECK(test, gap_says(test, POSTING_TOOL_WAITING_ALL, "") && !approval_kit_says("drafts_soon"));
}

static void t_a_new_form_shows_no_stale_row_before_the_tick(ctest_t *test) {
    gap_open(test);
    CHECK_EQ_I64(test, gap_tick(), EVSTEP_DONE);
    gap_form(test);
    CHECK(test, gap_says(test, POSTING_TOOL_WAITING, "waiting: 1\n") && approval_kit_says(GAP_SOON));
    CHECK(test, approval_kit_says(" state=draft ") && !approval_kit_says("state=stale"));
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_POST_STALE), 0u);
    CHECK_EQ_I64(test, gap_tick(), EVSTEP_DONE);
    CHECK(test, gap_says(test, POSTING_TOOL_WAITING, "waiting: 1\n") && !approval_kit_says("drafts_soon"));
    CHECK(test, approval_kit_says(" rev=2 ") && !approval_kit_says("state=stale"));
}

static void t_approve_in_the_gap_is_refused_until_the_draft_is_new(ctest_t *test) {
    gap_open(test);
    CHECK_EQ_I64(test, gap_tick(), EVSTEP_DONE);
    gap_form(test);
    CHECK(test, !place_kit_drafted_approve(test));
    CHECK_EQ_STR(test, approval_kit_says(GAP_REFUSED) ? GAP_REFUSED : approval_kit_reply(), GAP_REFUSED);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_POST_APPROVED), 0u);
    CHECK_EQ_I64(test, gap_tick(), EVSTEP_DONE);
    CHECK(test, place_kit_drafted_approve(test));
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_POST_APPROVED), 1u);
}

static void t_the_gap_is_the_same_after_a_restart(ctest_t *test) {
    gap_open(test);
    CHECK_EQ_I64(test, gap_tick(), EVSTEP_DONE);
    gap_form(test);
    approval_kit_restart(test);
    CHECK(test, !place_kit_drafted_approve(test));
    CHECK(test, approval_kit_says(GAP_REFUSED));
    CHECK_EQ_I64(test, gap_tick(), EVSTEP_DONE);
    CHECK(test, place_kit_drafted_approve(test));
}

static void gap_approve_period(ctest_t *test) {
    static const char post_label[] = "post: ";
    static const char hash_label[] = "content_hash: ";
    char args[GAP_PERIOD_ARGS];
    const char *post;
    const char *hash;
    CHECK(test, place_kit_drafted_tool(test, POSTING_TOOL_SHOW, ""));
    post = strstr(approval_kit_reply(), post_label);
    hash = strstr(approval_kit_reply(), hash_label);
    CHECK(test, post != NULL && hash != NULL);
    if (post == NULL || hash == NULL) return;
    (void)snprintf(args, sizeof args, "{\"from_utc\":1,\"to_utc\":4102444800,\"items\":[{\"post_id\":\"%.32s\",\"content_hash\":\"%.64s\"}]}",
                   post + strlen(post_label), hash + strlen(hash_label));
    (void)approval_kit_tool(test, POSTING_TOOL_APPROVE_PERIOD, args);
}

static void t_approve_period_refuses_in_the_gap_too(ctest_t *test) {
    gap_open(test);
    CHECK_EQ_I64(test, gap_tick(), EVSTEP_DONE);
    gap_form(test);
    gap_approve_period(test);
    CHECK(test, approval_kit_says("approved=0 refused=1") && approval_kit_says("the event or a setting changed after this draft was written"));
    CHECK_EQ_I64(test, gap_tick(), EVSTEP_DONE);
    gap_approve_period(test);
    CHECK(test, approval_kit_says("approved=1 refused=0"));
}

CTEST_SUITE("posting_gap_system",
            {"a_first_route_writes_nothing_itself_and_waiting_says_so", t_a_first_route_writes_nothing_itself_and_waiting_says_so},
            {"a_new_form_shows_no_stale_row_before_the_tick", t_a_new_form_shows_no_stale_row_before_the_tick},
            {"approve_in_the_gap_is_refused_until_the_draft_is_new", t_approve_in_the_gap_is_refused_until_the_draft_is_new},
            {"the_gap_is_the_same_after_a_restart", t_the_gap_is_the_same_after_a_restart},
            {"approve_period_refuses_in_the_gap_too", t_approve_period_refuses_in_the_gap_too})
