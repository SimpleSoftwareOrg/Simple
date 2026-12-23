#include <stdio.h>

#include "systems/posting/system/tests/posting_approval_kit.h"

enum {
    REVIEW_CHANNEL = 3,
    REVIEW_CAN_ALL = 3,
    REVIEW_FIRST_S = 700,
    REVIEW_STEP_S = 900,
    REVIEW_HOUR_S = 3600,
    REVIEW_ROOM = 512
};

static char review_body[REVIEW_ROOM];

static void review_answer(ctest_t *test, uint16_t status, const char *body) {
    e2e_answer_spec answer = {.status = status, .exchanged = 1u, .body = body};
    CHECK_EQ_I64(test, e2e_answer_latest_go(approval_kit_bench(), &answer), EVSTEP_DONE);
    e2e_drain_editorial(approval_kit_bench(), 3);
}

static void review_answer_state(ctest_t *test, const char *state) {
    int len = snprintf(review_body, sizeof review_body,
                       "{\"name\":\"accounts/100001/locations/200002/localPosts/live41\",\"state\":\"%s\"}", state);
    CHECK(test, len > 0 && len < REVIEW_ROOM);
    review_answer(test, 200, review_body);
}

static void review_answer_list(ctest_t *test, const char *state) {
    int len = snprintf(review_body, sizeof review_body,
                       "{\"localPosts\":[{\"name\":\"accounts/100001/locations/200002/localPosts/live41\",\"state\":\"%s\","
                       "\"createTime\":\"2027-01-15T08:01:30Z\",\"event\":{\"title\":\"Winter Show\",\"schedule\":{"
                       "\"startDate\":{\"year\":2027,\"month\":1,\"day\":15},\"startTime\":{\"hours\":12}}}}]}", state);
    CHECK(test, len > 0 && len < REVIEW_ROOM);
    review_answer(test, 200, review_body);
}

static void review_look(ctest_t *test, uint32_t after_s, const char *state) {
    uint32_t looks = approval_kit_count(CHANNELS_WATCH_STARTED);
    CHECK_EQ_I64(test, e2e_tick_channels_only(approval_kit_bench(), 1), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_channels_only(approval_kit_bench(), after_s), EVSTEP_DONE);
    CHECK_EQ_U64(test, approval_kit_count(CHANNELS_WATCH_STARTED), looks + 1u);
    review_answer_state(test, state);
}

static const publications_record *review_revision(uint32_t revision) {
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    (void)publications_key(approval_kit_post()->post_id, revision, REVIEW_CHANNEL, pub_id);
    return publications_by_id(posting_bench_pubs(approval_kit_bench()), pub_id);
}

static const publications_record *review_record(void) { return review_revision(1u); }

static uint32_t review_rows(uint8_t kind) {
    const posting_alerts_state *alerts = posting_bench_alerts(approval_kit_bench());
    uint32_t found = 0;
    for (uint32_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) {
        if (alerts->records[slot].active != 0 && alerts->records[slot].kind == kind) found += 1u;
    }
    return found;
}

static void review_send(ctest_t *test) {
    approval_kit_open(test, REVIEW_CHANNEL, REVIEW_CAN_ALL);
    approval_kit_schedule(test, REVIEW_CHANNEL, POSTING_BENCH_START_UTC + 50);
    CHECK_EQ_I64(test, e2e_tick_channels(approval_kit_bench(), 1), EVSTEP_DONE);
}

static void review_check(ctest_t *test, uint8_t confirmed, uint32_t rows) {
    CHECK_EQ_U64(test, review_record()->state, EDITORIAL_PUB_LIVE_STATE);
    CHECK_EQ_U64(test, review_record()->confirmed, confirmed);
    CHECK_EQ_U64(test, review_rows(POSTING_ALERT_NOT_SEEN), rows);
}

static void review_until_told(ctest_t *test) {
    review_send(test);
    review_answer_state(test, "PROCESSING");
    review_check(test, 0, 0);
    review_look(test, REVIEW_FIRST_S, "PROCESSING");
    review_check(test, 0, 0);
    for (uint32_t passed_s = REVIEW_FIRST_S; passed_s < REVIEW_HOUR_S + REVIEW_STEP_S; passed_s += REVIEW_STEP_S) {
        review_look(test, REVIEW_STEP_S, "PROCESSING");
    }
    review_check(test, 0, 1);
}

static void t_in_review_is_told_and_ends_when_the_post_is_seen(ctest_t *test) {
    review_until_told(test);
    review_look(test, REVIEW_STEP_S, "LIVE");
    review_check(test, 1, 0);
}

static void t_in_review_is_told_once_over_a_restart(ctest_t *test) {
    review_until_told(test);
    approval_kit_restart(test);
    review_look(test, REVIEW_STEP_S, "PROCESSING");
    review_check(test, 0, 1);
    CHECK_EQ_U64(test, posting_alerts_active(posting_bench_alerts(approval_kit_bench())), 1);
    CHECK_EQ_U64(test, approval_kit_count(CHANNELS_ALERT), 1);
}

static void t_in_review_then_rejected_is_one_other_row(ctest_t *test) {
    review_until_told(test);
    review_look(test, REVIEW_STEP_S, "REJECTED");
    review_check(test, 0, 0);
    CHECK_EQ_U64(test, review_rows(POSTING_ALERT_REJECTED_AFTER), 1);
}

static void review_find_lost(ctest_t *test, const char *state) {
    review_send(test);
    review_answer(test, 503, "{}");
    CHECK_EQ_I64(test, e2e_tick_channels(approval_kit_bench(), 1), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_channels(approval_kit_bench(), REVIEW_STEP_S), EVSTEP_DONE);
    review_answer_list(test, state);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_PUB_WAITS_PERSON), 0);
    CHECK_EQ_U64(test, approval_kit_count(CHANNELS_ALERT), 0);
}

static void t_in_review_a_lost_send_is_found_but_not_confirmed(ctest_t *test) {
    review_find_lost(test, "PROCESSING");
    review_check(test, 0, 0);
    review_look(test, REVIEW_FIRST_S, "LIVE");
    review_check(test, 1, 0);
}

static void t_in_review_a_rejected_lost_send_has_failed(ctest_t *test) {
    review_find_lost(test, "REJECTED");
    CHECK_EQ_U64(test, review_record()->state, EDITORIAL_PUB_FAILED_STATE);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_PUB_FAILED), 1);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_PUB_LIVE), 0);
}

static void t_in_review_a_corrected_post_is_looked_at_again(ctest_t *test) {
    const publications_record *changed;
    review_send(test);
    review_answer_state(test, "LIVE");
    review_look(test, REVIEW_FIRST_S, "LIVE");
    review_check(test, 1, 0);
    approval_kit_event(test, APPROVAL_KIT_START + REVIEW_HOUR_S, 1u);
    approval_kit_run_to_call(test);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Changed\""));
    CHECK(test, approval_kit_approve(test));
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 3);
    review_answer_state(test, "PROCESSING");
    changed = review_revision(approval_kit_post()->revision);
    CHECK(test, changed != NULL && changed != review_record());
    if (changed == NULL) return;
    CHECK_EQ_U64(test, changed->state, EDITORIAL_PUB_LIVE_STATE);
    CHECK_EQ_U64(test, changed->confirmed, 0);
    review_look(test, REVIEW_FIRST_S, "LIVE");
    CHECK_EQ_U64(test, changed->confirmed, 1);
}

static void review_withdrawn_then_answered(ctest_t *test, uint16_t status, const char *body) {
    review_send(test);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
    review_answer_state(test, "LIVE");
    CHECK_EQ_U64(test, review_record()->state, EDITORIAL_PUB_LIVE_STATE);
    CHECK_EQ_I64(test, e2e_tick_channels(approval_kit_bench(), 1), EVSTEP_DONE);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_PUB_FOLLOW_OP), 1);
    review_answer(test, status, body);
}

static void review_withdrawn_then_found(ctest_t *test) {
    review_send(test);
    review_answer(test, 503, "{}");
    CHECK_EQ_I64(test, e2e_tick_channels(approval_kit_bench(), 1), EVSTEP_DONE);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
    CHECK_EQ_I64(test, e2e_tick_channels(approval_kit_bench(), REVIEW_STEP_S), EVSTEP_DONE);
    review_answer_list(test, "LIVE");
    CHECK_EQ_U64(test, review_record()->state, EDITORIAL_PUB_LIVE_STATE);
    CHECK_EQ_I64(test, e2e_tick_channels(approval_kit_bench(), 1), EVSTEP_DONE);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_PUB_FOLLOW_OP), 0);
}

static void review_stays_quiet(ctest_t *test) {
    uint32_t calls = approval_kit_calls();
    for (uint32_t day = 0; day < 3u; day++) {
        CHECK_EQ_I64(test, e2e_tick_channels(approval_kit_bench(), 1), EVSTEP_DONE);
        CHECK_EQ_I64(test, e2e_tick_channels(approval_kit_bench(), 86400), EVSTEP_DONE);
    }
    CHECK_EQ_U64(test, approval_kit_calls(), calls);
    CHECK_EQ_U64(test, approval_kit_count(CHANNELS_WATCH_STARTED), 0);
    CHECK_EQ_U64(test, review_rows(POSTING_ALERT_POST_GONE), 0);
}

static void t_in_review_a_post_that_simple_deleted_is_not_told_as_gone(ctest_t *test) {
    review_withdrawn_then_answered(test, 200, "{}");
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_PUB_FOLLOW_CLOSED), 1);
    review_stays_quiet(test);
    CHECK_EQ_U64(test, posting_alerts_active(posting_bench_alerts(approval_kit_bench())), 0);
}

static void t_in_review_a_lost_deletion_has_one_alert_that_a_person_closes(ctest_t *test) {
    review_withdrawn_then_answered(test, 503, "{}");
    CHECK_EQ_U64(test, review_rows(POSTING_ALERT_UNKNOWN_GAVE_UP), 1);
    approval_kit_restart(test);
    review_stays_quiet(test);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
    review_stays_quiet(test);
    CHECK_EQ_U64(test, posting_alerts_active(posting_bench_alerts(approval_kit_bench())), 0);
}

static bool review_alert_says(ctest_t *test, const char *said) {
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    return approval_kit_says(said);
}

static void review_alert_stays(ctest_t *test, const char *said) {
    review_stays_quiet(test);
    CHECK(test, review_alert_says(test, said));
    approval_kit_restart(test);
    review_stays_quiet(test);
    CHECK(test, review_alert_says(test, said) && approval_kit_says("alerts: 1 "));
}

static void review_person_closes(ctest_t *test) {
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
    review_stays_quiet(test);
    CHECK(test, review_alert_says(test, "alerts: 0 "));
}

static bool review_resolve(ctest_t *test, const char *rest) {
    static char args[256];
    char hex[33];
    for (uint32_t index = 0; index < EDITORIAL_ID_BYTES; index++) {
        (void)snprintf(hex + index * 2u, 3u, "%02x", review_record()->pub_id[index]);
    }
    (void)snprintf(args, sizeof args, "{\"pub_id\":\"%s\"%s}", hex, rest);
    return approval_kit_tool(test, POSTING_TOOL_RESOLVE, args);
}

static void t_in_review_a_refused_deletion_stays_told_until_a_person_ends_it(ctest_t *test) {
    static const char refusal[] = "{\"error\":{\"code\":400,\"status\":\"INVALID_ARGUMENT\"}}";
    uint32_t calls;
    review_withdrawn_then_answered(test, 400, refusal);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_PUB_FOLLOW_CLOSED), 0);
    review_alert_stays(test, "alert kind=pub_attention");
    calls = approval_kit_calls();
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
    CHECK_EQ_I64(test, e2e_tick_channels(approval_kit_bench(), 1), EVSTEP_DONE);
    CHECK_EQ_U64(test, approval_kit_calls(), calls + 1u);
    review_answer(test, 400, refusal);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_PUB_FOLLOW_CLOSED), 0);
    review_alert_stays(test, "alert kind=pub_attention");
    review_person_closes(test);
}

static void t_in_review_a_person_who_still_sees_the_post_closes_nothing(ctest_t *test) {
    review_withdrawn_then_answered(test, 503, "{}");
    CHECK(test, !review_resolve(test, ",\"outcome\":\"online\""));
    CHECK(test, approval_kit_says("Nothing changed. The channel's answer to the deletion of this message was lost."));
    CHECK(test, approval_kit_says("if the message is still there, delete it by hand on the channel, then call withdraw."));
    CHECK(test, !approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Own words\""));
    CHECK(test, approval_kit_says("if the old message is still there, delete it by hand, then call withdraw"));
    review_alert_stays(test, "alert kind=unknown_gave_up");
    review_person_closes(test);
}

static void review_withdrawn_then_typed(ctest_t *test) {
    review_send(test);
    review_answer(test, 503, "{}");
    CHECK_EQ_I64(test, e2e_tick_channels(approval_kit_bench(), 1), EVSTEP_DONE);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
    for (uint32_t look = 0; look < 40u && approval_kit_count(EDITORIAL_PUB_WAITS_PERSON) == 0; look++) {
        uint32_t calls = approval_kit_calls();
        CHECK_EQ_I64(test, e2e_tick_channels(approval_kit_bench(), REVIEW_STEP_S), EVSTEP_DONE);
        if (approval_kit_calls() != calls) review_answer(test, 200, "{\"localPosts\":[],\"nextPageToken\":\"more\"}");
    }
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_PUB_WAITS_PERSON), 1);
    CHECK(test, review_resolve(test, ",\"outcome\":\"online\",\"message\":\"live41\""));
}

static void t_in_review_a_typed_number_stays_told_until_a_person_ends_it(ctest_t *test) {
    review_withdrawn_then_typed(test);
    CHECK_EQ_U64(test, review_record()->state, EDITORIAL_PUB_LIVE_STATE);
    review_alert_stays(test, "remove it by hand");
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_PUB_FOLLOW_OP), 0);
    review_person_closes(test);
}

static void t_in_review_a_post_that_a_look_found_is_not_deleted(ctest_t *test) {
    review_withdrawn_then_found(test);
    review_alert_stays(test, "delete it there by hand");
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_PUB_FOLLOW_OP), 0);
    review_person_closes(test);
}

CTEST_SUITE("posting_in_review_system",
            {"a_post_that_a_look_found_is_not_deleted", t_in_review_a_post_that_a_look_found_is_not_deleted},
            {"a_refused_deletion_stays_told_until_a_person_ends_it",
             t_in_review_a_refused_deletion_stays_told_until_a_person_ends_it},
            {"a_person_who_still_sees_the_post_closes_nothing", t_in_review_a_person_who_still_sees_the_post_closes_nothing},
            {"a_typed_number_stays_told_until_a_person_ends_it", t_in_review_a_typed_number_stays_told_until_a_person_ends_it},
            {"a_post_that_simple_deleted_is_not_told_as_gone", t_in_review_a_post_that_simple_deleted_is_not_told_as_gone},
            {"a_lost_deletion_has_one_alert_that_a_person_closes",
             t_in_review_a_lost_deletion_has_one_alert_that_a_person_closes},
            {"a_corrected_post_is_looked_at_again", t_in_review_a_corrected_post_is_looked_at_again},
            {"is_told_and_ends_when_the_post_is_seen", t_in_review_is_told_and_ends_when_the_post_is_seen},
            {"is_told_once_over_a_restart", t_in_review_is_told_once_over_a_restart},
            {"then_rejected_is_one_other_row", t_in_review_then_rejected_is_one_other_row},
            {"a_lost_send_is_found_but_not_confirmed", t_in_review_a_lost_send_is_found_but_not_confirmed},
            {"a_rejected_lost_send_has_failed", t_in_review_a_rejected_lost_send_has_failed})
