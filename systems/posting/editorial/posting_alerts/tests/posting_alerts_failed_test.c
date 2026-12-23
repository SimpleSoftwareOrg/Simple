#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_alerts/posting_alerts.h"

enum { FAILED_ALERT_DUE = 1800000000, FAILED_ALERT_CHANNEL = 2, FAILED_ALERT_BURST = 64 };

static posting_alerts_state failed_alert_state;

static void failed_alert_id(uint8_t out[EDITORIAL_ID_BYTES], uint32_t number) {
    memset(out, 0, EDITORIAL_ID_BYTES);
    memcpy(out, &number, sizeof number);
    out[15] = 1;
}

static void failed_alert_fold(ctest_t *test, uint16_t kind, uint32_t len, const void *payload) {
    ev_head head = {.kind = kind, .len = len, .time_us = FAILED_ALERT_DUE * INT64_C(1000000)};
    CHECK(test, posting_alerts_fold(&failed_alert_state, &head, payload));
}

static void failed_alert_draft(ctest_t *test, uint32_t number, uint32_t revision) {
    editorial_post_drafted event = {.event_start_utc = FAILED_ALERT_DUE + 7200, .revision = revision, .channel = FAILED_ALERT_CHANNEL};
    failed_alert_id(event.post_id, number);
    failed_alert_fold(test, EDITORIAL_POST_DRAFTED, sizeof event, &event);
}

static void failed_alert_plan(ctest_t *test, uint32_t number, uint32_t revision) {
    editorial_post_approved approved = {.revision = revision, .person = 1u};
    editorial_post_scheduled event = {.due_utc = FAILED_ALERT_DUE, .revision = revision, .channel = FAILED_ALERT_CHANNEL};
    failed_alert_draft(test, number, revision);
    failed_alert_id(approved.post_id, number);
    failed_alert_id(event.post_id, number);
    failed_alert_fold(test, EDITORIAL_POST_APPROVED, sizeof approved, &approved);
    failed_alert_fold(test, EDITORIAL_POST_SCHEDULED, sizeof event, &event);
}

static void failed_alert_send(ctest_t *test, uint32_t number) {
    editorial_pub_due due = {.revision = 1u, .channel = FAILED_ALERT_CHANNEL, .mode = EDITORIAL_MODE_API};
    failed_alert_id(due.post_id, number);
    failed_alert_id(due.pub_id, number + 1000u);
    failed_alert_fold(test, EDITORIAL_PUB_DUE, sizeof due, &due);
}

static void failed_alert_fail(ctest_t *test, uint32_t number, uint8_t actor) {
    editorial_pub_failed event = {.channel = FAILED_ALERT_CHANNEL, .actor = actor};
    failed_alert_id(event.pub_id, number + 1000u);
    failed_alert_fold(test, EDITORIAL_PUB_FAILED, sizeof event, &event);
}

static const posting_alert_record *failed_alert_of(uint32_t number) {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    failed_alert_id(post_id, number);
    return posting_alerts_failed_of(&failed_alert_state, post_id);
}

static void failed_alert_open(ctest_t *test) {
    posting_alerts_init(&failed_alert_state);
    failed_alert_plan(test, 1, 1u);
    failed_alert_send(test, 1);
    failed_alert_fail(test, 1, EDITORIAL_PUB_ACTOR_SYSTEM);
}

static void t_failed_alert_names_the_post_and_its_time(ctest_t *test) {
    const posting_alert_record *record;
    failed_alert_open(test);
    record = failed_alert_of(1);
    CHECK(test, record != NULL);
    if (record == NULL) return;
    CHECK_EQ_I64(test, record->due_utc, FAILED_ALERT_DUE);
    CHECK_EQ_U64(test, record->channel, FAILED_ALERT_CHANNEL);
    CHECK_EQ_U64(test, record->severity, POSTING_ALERT_SEVERITY_PERSON);
    CHECK_EQ_U64(test, posting_alerts_active(&failed_alert_state), 1);
}

static void t_failed_alert_stays_one_until_the_next_plan(ctest_t *test) {
    failed_alert_open(test);
    failed_alert_draft(test, 1, 2u);
    CHECK_EQ_U64(test, posting_alerts_active(&failed_alert_state), 1);
    failed_alert_plan(test, 1, 2u);
    CHECK_EQ_U64(test, posting_alerts_active(&failed_alert_state), 0);
    failed_alert_open(test);
    failed_alert_send(test, 1);
    CHECK_EQ_U64(test, posting_alerts_active(&failed_alert_state), 0);
    failed_alert_fail(test, 1, EDITORIAL_PUB_ACTOR_WORKER);
    CHECK(test, failed_alert_of(1) != NULL);
}

static void t_failed_alert_ends_when_a_person_gives_the_post_up(ctest_t *test) {
    editorial_post_withdrawn withdrawn = {.revision = 1u, .reason = EDITORIAL_WITHDRAW_PERSON};
    editorial_post_rejected rejected = {.revision = 1u, .reason = EDITORIAL_POST_REJECT_DECLINED};
    failed_alert_id(withdrawn.post_id, 1);
    failed_alert_id(rejected.post_id, 1);
    failed_alert_open(test);
    failed_alert_fold(test, EDITORIAL_POST_WITHDRAWN, sizeof withdrawn, &withdrawn);
    CHECK_EQ_U64(test, posting_alerts_active(&failed_alert_state), 0);
    failed_alert_fail(test, 1, EDITORIAL_PUB_ACTOR_SYSTEM);
    CHECK_EQ_U64(test, posting_alerts_active(&failed_alert_state), 0);
    failed_alert_open(test);
    failed_alert_fold(test, EDITORIAL_POST_REJECTED, sizeof rejected, &rejected);
    CHECK_EQ_U64(test, posting_alerts_active(&failed_alert_state), 0);
}

static void t_failed_alert_gives_way_to_a_clearer_one(ctest_t *test) {
    editorial_post_missed missed = {.due_utc = FAILED_ALERT_DUE, .channel = FAILED_ALERT_CHANNEL, .revision = 1u};
    editorial_post_stale stale = {.revision = 1u, .reason = EDITORIAL_STALE_EVENT_CHANGED};
    failed_alert_id(missed.post_id, 1);
    failed_alert_id(stale.post_id, 1);
    failed_alert_open(test);
    failed_alert_fold(test, EDITORIAL_POST_MISSED, sizeof missed, &missed);
    CHECK_EQ_U64(test, posting_alerts_active(&failed_alert_state), 1);
    CHECK(test, failed_alert_of(1) == NULL);
    failed_alert_fail(test, 1, EDITORIAL_PUB_ACTOR_SYSTEM);
    CHECK_EQ_U64(test, posting_alerts_active(&failed_alert_state), 1);
    failed_alert_open(test);
    failed_alert_fold(test, EDITORIAL_POST_STALE, sizeof stale, &stale);
    CHECK_EQ_U64(test, posting_alerts_active(&failed_alert_state), 1);
    CHECK(test, posting_alerts_lost_of(&failed_alert_state, stale.post_id) != NULL);
}

static void t_failed_alert_is_not_for_a_report_of_a_person_or_an_edit(ctest_t *test) {
    posting_alerts_init(&failed_alert_state);
    failed_alert_plan(test, 1, 1u);
    failed_alert_send(test, 1);
    failed_alert_fail(test, 1, EDITORIAL_PUB_ACTOR_PERSON);
    failed_alert_fail(test, 9, EDITORIAL_PUB_ACTOR_SYSTEM);
    CHECK_EQ_U64(test, posting_alerts_active(&failed_alert_state), 0);
}

static void t_failed_alert_loses_none_of_a_burst(ctest_t *test) {
    posting_alerts_init(&failed_alert_state);
    for (uint32_t number = 1; number <= FAILED_ALERT_BURST; number++) {
        failed_alert_plan(test, number, 1u);
        failed_alert_send(test, number);
    }
    for (uint32_t number = 1; number <= FAILED_ALERT_BURST; number++) {
        failed_alert_fail(test, number, EDITORIAL_PUB_ACTOR_SYSTEM);
    }
    CHECK_EQ_U64(test, posting_alerts_active(&failed_alert_state), FAILED_ALERT_BURST);
    CHECK_EQ_U64(test, posting_alerts_dropped(&failed_alert_state), 0);
}

CTEST_SUITE("posting_alerts_failed",
            {"names_the_post_and_its_time", t_failed_alert_names_the_post_and_its_time},
            {"stays_one_until_the_next_plan", t_failed_alert_stays_one_until_the_next_plan},
            {"ends_when_a_person_gives_the_post_up", t_failed_alert_ends_when_a_person_gives_the_post_up},
            {"gives_way_to_a_clearer_one", t_failed_alert_gives_way_to_a_clearer_one},
            {"is_not_for_a_report_of_a_person_or_an_edit", t_failed_alert_is_not_for_a_report_of_a_person_or_an_edit},
            {"loses_none_of_a_burst", t_failed_alert_loses_none_of_a_burst})
