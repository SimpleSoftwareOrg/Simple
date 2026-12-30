#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_pub_derive/posting_pub_derive.h"
#include "systems/posting/system/tests/posting_approval_kit.h"
#include "systems/posting/system/tests/posting_composed_kit.h"
#include "systems/posting/system/tests/posting_place_kit.h"

enum { LOST_BOT = 1, LOST_EDITS = 1, LOST_EDITS_AND_DELETES = 3, LOST_HOUR_S = 3600 };

static const char LOST_LIVE[] =
    "{\"ok\":true,\"result\":{\"message_id\":42,\"chat\":{\"id\":-1009998887776,\"type\":\"channel\"}}}";

static void lost_no_answer(ctest_t *test) {
    static const e2e_answer_spec lost = {.status = 502u, .outcome = 0u, .exchanged = 1u, .body = "{\"bad\":true}"};
    CHECK_EQ_I64(test, e2e_answer_latest_go(approval_kit_bench(), &lost), EVSTEP_DONE);
    for (uint32_t round = 0; round < 3; round++) approval_kit_run_to_call(test);
}

static void lost_move_to(ctest_t *test, int64_t hours) {
    approval_kit_event(test, APPROVAL_KIT_START + hours * LOST_HOUR_S, 1);
    for (uint32_t round = 0; round < 3; round++) approval_kit_run_to_call(test);
}

static void lost_send(ctest_t *test, uint16_t flags) {
    approval_kit_open(test, LOST_BOT, flags);
    approval_kit_schedule(test, LOST_BOT, POSTING_BENCH_START_UTC + 60);
    approval_kit_run_to_call(test);
}

static void lost_go_live(ctest_t *test, uint16_t flags) {
    lost_send(test, flags);
    approval_kit_answer(test, LOST_LIVE);
}

static void lost_pub(uint32_t revision, char hex[33]) {
    uint8_t pub_id[EDITORIAL_ID_BYTES] = {0};
    (void)publications_key(approval_kit_post()->post_id, revision, LOST_BOT, pub_id);
    for (uint32_t index = 0; index < EDITORIAL_ID_BYTES; index++) (void)snprintf(hex + 2u * index, 3u, "%02x", (unsigned)pub_id[index]);
}

static bool lost_resolve(ctest_t *test, uint32_t revision, const char *more) {
    char args[160];
    char hex[33];
    lost_pub(revision, hex);
    (void)snprintf(args, sizeof args, "{\"pub_id\":\"%s\"%s}", hex, more);
    return approval_kit_tool(test, POSTING_TOOL_RESOLVE, args);
}

static bool lost_resolve_online(ctest_t *test, uint32_t revision) {
    return lost_resolve(test, revision, ",\"outcome\":\"online\",\"message\":\"42\"");
}

static bool lost_alerts(ctest_t *test) {
    return approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}");
}

static void lost_change_is_left_to_the_person(ctest_t *test) {
    CHECK(test, approval_kit_approve(test) && approval_kit_says("Simple has changed nothing"));
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
    CHECK(test, lost_resolve(test, 2u, ",\"outcome\":\"online\""));
    CHECK(test, lost_alerts(test) && approval_kit_says("alerts: 0 "));
}

static void t_a_send_found_online_after_a_move_gets_a_new_version(ctest_t *test) {
    lost_send(test, LOST_EDITS);
    lost_no_answer(test);
    lost_move_to(test, 2);
    CHECK(test, lost_resolve_online(test, approval_kit_post()->revision));
    for (uint32_t round = 0; round < 3; round++) approval_kit_run_to_call(test);
    CHECK(test, lost_alerts(test));
    CHECK(test, approval_kit_says("the old text is still online"));
    CHECK(test, approval_kit_says(" do=a new version is ready: look at it with show, then approve it"));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, "") && approval_kit_says("state: draft\n"));
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
    lost_change_is_left_to_the_person(test);
}

static void lost_the_edit(ctest_t *test) {
    lost_go_live(test, LOST_EDITS);
    lost_move_to(test, 1);
    CHECK(test, approval_kit_approve(test));
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 2);
    CHECK(test, lost_alerts(test) && approval_kit_says(" do=nothing, the new version is approved"));
    lost_no_answer(test);
}

static void lost_edit_leads_to_resolve(ctest_t *test, uint32_t revision) {
    char hex[33];
    char step[64];
    lost_pub(revision, hex);
    (void)snprintf(step, sizeof step, " action=resolve pub_id=%s", hex);
    CHECK(test, lost_alerts(test));
    CHECK(test, approval_kit_says("it is not known whether the new text is online"));
    CHECK(test, approval_kit_says(step) && approval_kit_says(" do=look whether the new text is online and call resolve"));
    CHECK(test, !approval_kit_says("do=nothing") && !approval_kit_says("the old text is still online"));
}

static void t_a_lost_edit_leads_to_resolve(ctest_t *test) {
    uint32_t revision;
    lost_the_edit(test);
    revision = approval_kit_post()->revision;
    lost_edit_leads_to_resolve(test, revision);
    approval_kit_restart(test);
    lost_edit_leads_to_resolve(test, revision);
    lost_move_to(test, 3);
    lost_edit_leads_to_resolve(test, revision);
    CHECK_EQ_U64(test, approval_kit_calls(), 2);
}

static void t_a_found_edit_ends_the_question(ctest_t *test) {
    lost_the_edit(test);
    CHECK(test, lost_resolve_online(test, approval_kit_post()->revision));
    for (uint32_t round = 0; round < 3; round++) approval_kit_run_to_call(test);
    CHECK(test, lost_alerts(test));
    CHECK(test, !approval_kit_says("it is not known whether") && !approval_kit_says(" action=resolve"));
}

static void lost_drafted_live(ctest_t *test) {
    editorial_route_set rule = place_kit_rule(1, 0);
    approval_kit_open(test, LOST_BOT, LOST_EDITS_AND_DELETES);
    CHECK_EQ_I64(test, e2e_plain_rule(approval_kit_bench(), LOST_BOT, 0), EVSTEP_DONE);
    place_kit_ids(test, 0, PLACE_KIT_MAIN);
    place_kit_drafting_on(test, 1);
    place_kit_route(test, &rule);
    place_kit_event(test, 1, 0, 0);
    CHECK(test, place_kit_drafted_approve(test));
    CHECK(test, place_kit_drafted_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
    approval_kit_run_to_call(test);
    approval_kit_answer(test, LOST_LIVE);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
}

static void lost_the_deletion(ctest_t *test) {
    CHECK(test, place_kit_drafted_tool(test, POSTING_TOOL_WITHDRAW, ""));
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 2);
    lost_no_answer(test);
}

static void lost_only_the_deletion_is_told(ctest_t *test) {
    CHECK(test, lost_alerts(test));
    CHECK(test, approval_kit_says("the channel's answer to a deletion was lost"));
    CHECK(test, !approval_kit_says("the event of a live post changed"));
    CHECK(test, !approval_kit_says("choose a text") && !approval_kit_says("then approve"));
}

static void t_a_move_after_a_lost_deletion_is_not_told(ctest_t *test) {
    lost_drafted_live(test);
    lost_the_deletion(test);
    lost_move_to(test, 1);
    lost_only_the_deletion_is_told(test);
}

static void t_a_withdrawal_ends_the_choice_of_a_text(ctest_t *test) {
    lost_drafted_live(test);
    lost_move_to(test, 1);
    CHECK(test, lost_alerts(test) && approval_kit_says("the event of a live post changed"));
    lost_the_deletion(test);
    lost_only_the_deletion_is_told(test);
}

CTEST_SUITE("posting_follow_lost",
            {"a_send_found_online_after_a_move_gets_a_new_version", t_a_send_found_online_after_a_move_gets_a_new_version},
            {"a_lost_edit_leads_to_resolve", t_a_lost_edit_leads_to_resolve},
            {"a_found_edit_ends_the_question", t_a_found_edit_ends_the_question},
            {"a_move_after_a_lost_deletion_is_not_told", t_a_move_after_a_lost_deletion_is_not_told},
            {"a_withdrawal_ends_the_choice_of_a_text", t_a_withdrawal_ends_the_choice_of_a_text})
