#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_alerts/posting_alerts.h"

enum { LOST_ALERT_DUE = 1800000000, LOST_ALERT_CHANNELS = 4 };

static posting_alerts_state lost_alert_state;

static void lost_alert_id(uint8_t out[EDITORIAL_ID_BYTES], uint32_t number) {
    memset(out, 0, EDITORIAL_ID_BYTES);
    memcpy(out, &number, sizeof number);
    out[15] = 1;
}

static void lost_alert_fold(ctest_t *test, uint16_t kind, uint32_t len, const void *payload) {
    ev_head head = {.kind = kind, .len = len, .time_us = LOST_ALERT_DUE * INT64_C(1000000)};
    CHECK(test, posting_alerts_fold(&lost_alert_state, &head, payload));
}

static void lost_alert_draft(ctest_t *test, uint32_t number, uint32_t revision) {
    editorial_post_drafted event = {.event_start_utc = LOST_ALERT_DUE + 7200, .revision = revision,
                                    .channel = (uint8_t)(1u + number % LOST_ALERT_CHANNELS)};
    lost_alert_id(event.post_id, number);
    lost_alert_fold(test, EDITORIAL_POST_DRAFTED, sizeof event, &event);
}

static void lost_alert_approve(ctest_t *test, uint32_t number) {
    editorial_post_approved event = {.revision = 1u, .person = 1u};
    lost_alert_id(event.post_id, number);
    lost_alert_fold(test, EDITORIAL_POST_APPROVED, sizeof event, &event);
}

static void lost_alert_schedule(ctest_t *test, uint32_t number) {
    editorial_post_scheduled event = {.due_utc = LOST_ALERT_DUE, .revision = 1u,
                                      .channel = (uint8_t)(1u + number % LOST_ALERT_CHANNELS)};
    lost_alert_id(event.post_id, number);
    lost_alert_fold(test, EDITORIAL_POST_SCHEDULED, sizeof event, &event);
}

static void lost_alert_stale_for(ctest_t *test, uint32_t number, uint8_t reason) {
    editorial_post_stale event = {.revision = 1u, .reason = reason};
    lost_alert_id(event.post_id, number);
    lost_alert_fold(test, EDITORIAL_POST_STALE, sizeof event, &event);
}

static void lost_alert_stale(ctest_t *test, uint32_t number) { lost_alert_stale_for(test, number, EDITORIAL_STALE_EVENT_CHANGED); }

static void lost_alert_plan(ctest_t *test, uint32_t number) {
    lost_alert_draft(test, number, 1u);
    lost_alert_approve(test, number);
    lost_alert_schedule(test, number);
}

static const posting_alert_record *lost_alert_of(uint32_t number) {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    lost_alert_id(post_id, number);
    return posting_alerts_lost_of(&lost_alert_state, post_id);
}

static void lost_alert_open(ctest_t *test) {
    posting_alerts_init(&lost_alert_state);
    lost_alert_plan(test, 1);
    lost_alert_stale(test, 1);
}

static void t_lost_alert_opens_at_once_with_the_plan(ctest_t *test) {
    const posting_alert_record *record;
    lost_alert_open(test);
    record = lost_alert_of(1);
    CHECK(test, record != NULL);
    if (record == NULL) return;
    CHECK_EQ_I64(test, record->due_utc, LOST_ALERT_DUE);
    CHECK_EQ_U64(test, record->channel, 2);
    CHECK_EQ_U64(test, record->reason, EDITORIAL_STALE_EVENT_CHANGED);
    CHECK_EQ_U64(test, record->severity, POSTING_ALERT_SEVERITY_PERSON);
    CHECK_EQ_U64(test, posting_alerts_active(&lost_alert_state), 1);
}

static void t_lost_alert_needs_a_planned_time(ctest_t *test) {
    posting_alerts_init(&lost_alert_state);
    lost_alert_draft(test, 1, 1u);
    lost_alert_approve(test, 1);
    lost_alert_stale(test, 1);
    CHECK_EQ_U64(test, posting_alerts_active(&lost_alert_state), 0);
}

static void t_lost_alert_tells_a_stopped_post_without_a_time(ctest_t *test) {
    posting_alerts_init(&lost_alert_state);
    lost_alert_draft(test, 1, 1u);
    lost_alert_approve(test, 1);
    lost_alert_stale_for(test, 1, EDITORIAL_STALE_EVENT_WITHHELD);
    CHECK(test, lost_alert_of(1) != NULL && lost_alert_of(1)->due_utc == 0);
    lost_alert_draft(test, 1, 2u);
    CHECK(test, lost_alert_of(1) != NULL);
    lost_alert_approve(test, 1);
    CHECK(test, lost_alert_of(1) == NULL);
    CHECK_EQ_U64(test, posting_alerts_active(&lost_alert_state), 0);
}

static void t_lost_alert_of_a_stopped_plan_waits_for_a_new_time(ctest_t *test) {
    posting_alerts_init(&lost_alert_state);
    lost_alert_plan(test, 1);
    lost_alert_stale_for(test, 1, EDITORIAL_STALE_EVENT_WITHHELD);
    CHECK(test, lost_alert_of(1) != NULL && lost_alert_of(1)->due_utc == LOST_ALERT_DUE);
    lost_alert_draft(test, 1, 2u);
    lost_alert_approve(test, 1);
    CHECK(test, lost_alert_of(1) != NULL);
    lost_alert_schedule(test, 1);
    CHECK(test, lost_alert_of(1) == NULL);
}

static void t_lost_alert_stays_until_the_post_is_planned_again(ctest_t *test) {
    lost_alert_open(test);
    lost_alert_draft(test, 1, 2u);
    CHECK_EQ_U64(test, posting_alerts_active(&lost_alert_state), 1);
    lost_alert_approve(test, 1);
    CHECK(test, lost_alert_of(1) != NULL);
    lost_alert_schedule(test, 1);
    CHECK_EQ_U64(test, posting_alerts_active(&lost_alert_state), 0);
    lost_alert_draft(test, 1, 3u);
    CHECK_EQ_U64(test, posting_alerts_active(&lost_alert_state), 1);
    CHECK(test, lost_alert_of(1) == NULL);
}

static void t_lost_alert_ends_when_a_person_gives_the_post_up(ctest_t *test) {
    editorial_post_withdrawn withdrawn = {.revision = 1u, .reason = EDITORIAL_WITHDRAW_PERSON};
    editorial_post_rejected rejected = {.revision = 1u, .reason = EDITORIAL_POST_REJECT_DECLINED};
    lost_alert_id(withdrawn.post_id, 1);
    lost_alert_id(rejected.post_id, 1);
    lost_alert_open(test);
    lost_alert_fold(test, EDITORIAL_POST_WITHDRAWN, sizeof withdrawn, &withdrawn);
    CHECK_EQ_U64(test, posting_alerts_active(&lost_alert_state), 0);
    lost_alert_open(test);
    lost_alert_fold(test, EDITORIAL_POST_REJECTED, sizeof rejected, &rejected);
    CHECK_EQ_U64(test, posting_alerts_active(&lost_alert_state), 0);
}

static void lost_alert_send(ctest_t *test, bool live) {
    editorial_pub_due due = {.revision = 1u, .channel = 2, .mode = EDITORIAL_MODE_API};
    editorial_pub_live done = {.channel = 2};
    editorial_pub_failed refused = {.channel = 2};
    posting_alerts_init(&lost_alert_state);
    lost_alert_plan(test, 1);
    lost_alert_id(due.post_id, 1);
    lost_alert_id(due.pub_id, 77);
    memcpy(done.pub_id, due.pub_id, EDITORIAL_ID_BYTES);
    memcpy(refused.pub_id, due.pub_id, EDITORIAL_ID_BYTES);
    lost_alert_fold(test, EDITORIAL_PUB_DUE, sizeof due, &due);
    if (live) lost_alert_fold(test, EDITORIAL_PUB_LIVE, sizeof done, &done);
    else lost_alert_fold(test, EDITORIAL_PUB_FAILED, sizeof refused, &refused);
    lost_alert_stale(test, 1);
}

static void t_lost_alert_knows_a_sent_post_from_a_refused_one(ctest_t *test) {
    lost_alert_send(test, true);
    CHECK(test, lost_alert_of(1) == NULL);
    lost_alert_send(test, false);
    CHECK(test, lost_alert_of(1) != NULL);
}

static void lost_alert_on_its_way(ctest_t *test, uint8_t live_pub) {
    editorial_pub_due due = {.revision = 1u, .channel = 2, .mode = EDITORIAL_MODE_API};
    editorial_pub_live done = {.channel = 2};
    posting_alerts_init(&lost_alert_state);
    lost_alert_plan(test, 1);
    lost_alert_id(due.post_id, 1);
    lost_alert_id(due.pub_id, 77);
    lost_alert_id(done.pub_id, live_pub);
    lost_alert_fold(test, EDITORIAL_PUB_DUE, sizeof due, &due);
    lost_alert_stale(test, 1);
    CHECK(test, lost_alert_of(1) != NULL);
    lost_alert_fold(test, EDITORIAL_PUB_LIVE, sizeof done, &done);
}

static void t_lost_alert_ends_when_the_send_on_its_way_arrives(ctest_t *test) {
    lost_alert_on_its_way(test, 77);
    CHECK(test, lost_alert_of(1) == NULL);
    lost_alert_on_its_way(test, 78);
    CHECK(test, lost_alert_of(1) != NULL);
}

static void t_lost_alert_loses_none_of_a_burst(ctest_t *test) {
    posting_alerts_init(&lost_alert_state);
    for (uint32_t number = 1; number <= POSTING_ALERTS_CAP; number++) lost_alert_plan(test, number);
    for (uint32_t number = 1; number <= POSTING_ALERTS_CAP; number++) lost_alert_stale(test, number);
    CHECK_EQ_U64(test, posting_alerts_active(&lost_alert_state), POSTING_ALERTS_CAP);
    CHECK_EQ_U64(test, posting_alerts_dropped(&lost_alert_state), 0);
    CHECK_EQ_U64(test, posting_alerts_unapplied(&lost_alert_state), 0);
}

CTEST_SUITE("posting_alerts_lost",
            {"opens_at_once_with_the_plan", t_lost_alert_opens_at_once_with_the_plan},
            {"needs_a_planned_time", t_lost_alert_needs_a_planned_time},
            {"tells_a_stopped_post_without_a_time", t_lost_alert_tells_a_stopped_post_without_a_time},
            {"of_a_stopped_plan_waits_for_a_new_time", t_lost_alert_of_a_stopped_plan_waits_for_a_new_time},
            {"stays_until_the_post_is_planned_again", t_lost_alert_stays_until_the_post_is_planned_again},
            {"ends_when_a_person_gives_the_post_up", t_lost_alert_ends_when_a_person_gives_the_post_up},
            {"ends_when_the_send_on_its_way_arrives", t_lost_alert_ends_when_the_send_on_its_way_arrives},
            {"knows_a_sent_post_from_a_refused_one", t_lost_alert_knows_a_sent_post_from_a_refused_one},
            {"loses_none_of_a_burst", t_lost_alert_loses_none_of_a_burst})
