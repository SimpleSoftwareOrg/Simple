#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/missed_words/missed_words.h"
#include "systems/posting/editorial/posting_view/src/posting_view_internal.h"

enum { ROWS_NOW = 1800000000, ROWS_DAY = 86400, ROWS_GOOGLE = 3 };

static posts_state row_unit_posts;
static posting_alerts_state row_unit_alerts;
static posting_content_state row_unit_content;
static char row_unit_text[512];
static const posting_view_facts row_unit_facts = {.posts = &row_unit_posts, .alerts = &row_unit_alerts,
                                                  .content = &row_unit_content, .now_utc = ROWS_NOW};

static void row_unit_open(void) {
    memset(&row_unit_posts, 0, sizeof row_unit_posts);
    memset(&row_unit_alerts, 0, sizeof row_unit_alerts);
    memset(&row_unit_content, 0, sizeof row_unit_content);
}

static posts_entry *row_unit_post(uint8_t num, uint8_t state, int64_t start_after_s) {
    posts_entry *entry = &row_unit_posts.entries[num];
    memset(entry, 0, sizeof *entry);
    entry->post_id[0] = num;
    entry->event_id[0] = num;
    entry->state = state;
    entry->revision = 1u;
    entry->channel = ROWS_GOOGLE;
    entry->event_start_utc = ROWS_NOW + start_after_s;
    return entry;
}

static posting_alert_record *row_unit_alert(uint8_t num, uint8_t kind, uint8_t reason) {
    posting_alert_record *record = &row_unit_alerts.records[num];
    memset(record, 0, sizeof *record);
    record->post_id[0] = num;
    record->subject[0] = num;
    record->kind = kind;
    record->reason = reason;
    record->channel = ROWS_GOOGLE;
    record->active = 1u;
    record->last_us = (int64_t)ROWS_NOW * 1000000;
    return record;
}

static void row_unit_missed(uint8_t num, uint8_t reason, int64_t start_after_s) {
    (void)row_unit_post(num, EDITORIAL_POST_SCHEDULED_STATE, start_after_s);
    (void)row_unit_alert(num, POSTING_ALERT_POST_MISSED, reason);
}

static bool row_unit_shown(uint8_t num) {
    return posting_rows_alert_shown(&row_unit_facts, &row_unit_alerts.records[num]);
}

static void t_rows_of_a_post_end_with_its_event(ctest_t *test) {
    static const uint8_t kinds[4] = {POSTING_ALERT_DRAFT_WAIT, POSTING_ALERT_POST_MISSED, POSTING_ALERT_APPROVAL_LOST,
                                     POSTING_ALERT_POST_FAILED};
    row_unit_open();
    for (uint8_t index = 0; index < 4u; index++) {
        (void)row_unit_post(1u, EDITORIAL_POST_DRAFT, -ROWS_DAY);
        (void)row_unit_alert(1u, kinds[index], MISSED_WORDS_LATE);
        CHECK(test, !row_unit_shown(1u));
        (void)row_unit_post(1u, EDITORIAL_POST_DRAFT, 1 - ROWS_DAY);
        CHECK(test, row_unit_shown(1u) == (kinds[index] != POSTING_ALERT_DRAFT_WAIT));
        (void)row_unit_post(1u, EDITORIAL_POST_DRAFT, 1);
        CHECK(test, row_unit_shown(1u));
    }
}

static void t_rows_of_other_kinds_stay(ctest_t *test) {
    row_unit_open();
    (void)row_unit_post(1u, EDITORIAL_POST_SCHEDULED_STATE, -3 * ROWS_DAY);
    for (uint8_t kind = 1u; kind <= POSTING_ALERT_MAX; kind++) {
        (void)row_unit_alert(1u, kind, MISSED_WORDS_LATE);
        CHECK(test, row_unit_shown(1u) != posting_alerts_ends_with_event(kind));
    }
    row_unit_alerts.records[1].active = 0u;
    CHECK(test, !row_unit_shown(1u));
}

static void t_rows_of_a_switched_off_channel_are_one_line(ctest_t *test) {
    posting_view_buf buf = {.data = row_unit_text, .cap = sizeof row_unit_text - 1u};
    row_unit_open();
    row_unit_missed(5u, MISSED_WORDS_CHANNEL_OFF, -3 * ROWS_DAY);
    row_unit_missed(6u, MISSED_WORDS_CHANNEL_OFF, ROWS_DAY);
    row_unit_missed(7u, MISSED_WORDS_CHANNEL_OFF, 60);
    row_unit_missed(8u, MISSED_WORDS_LATE, 60);
    row_unit_missed(9u, MISSED_WORDS_CHANNEL_OFF, 60);
    row_unit_alerts.records[9].channel = 4u;
    CHECK(test, row_unit_shown(5u) && !row_unit_shown(6u) && !row_unit_shown(7u) && row_unit_shown(8u) && row_unit_shown(9u));
    memset(row_unit_text, 0, sizeof row_unit_text);
    CHECK(test, posting_rows_put_not_sent(&buf, &row_unit_facts, &row_unit_alerts.records[5]));
    CHECK(test, strstr(row_unit_text, " channel=3 severity=info count=3 reason=3 approved posts were not sent") != NULL);
    CHECK(test, strstr(row_unit_text, " do=look at waiting, 2 can still be scheduled again\n") != NULL);
    CHECK(test, !posting_rows_put_not_sent(&buf, &row_unit_facts, &row_unit_alerts.records[8]));
}

static void t_rows_of_old_posts_stand_for_a_week(ctest_t *test) {
    row_unit_open();
    row_unit_missed(5u, MISSED_WORDS_CHANNEL_OFF, -3 * ROWS_DAY);
    row_unit_missed(6u, MISSED_WORDS_CHANNEL_OFF, -3 * ROWS_DAY);
    row_unit_alerts.records[5].last_us = ((int64_t)ROWS_NOW - 7 * ROWS_DAY) * 1000000;
    row_unit_alerts.records[6].last_us = ((int64_t)ROWS_NOW - 7 * ROWS_DAY + 1) * 1000000;
    CHECK(test, !row_unit_shown(5u) && row_unit_shown(6u));
    row_unit_alerts.records[6].last_us = ((int64_t)ROWS_NOW + ROWS_DAY) * 1000000;
    CHECK(test, row_unit_shown(6u));
}

static bool row_unit_closed(uint8_t pub_state, int64_t due_after_s) {
    publications_record rec = {.state = pub_state, .due_utc = ROWS_NOW + due_after_s};
    return posting_rows_closed(&row_unit_facts, &row_unit_posts.entries[1], &rec);
}

static void t_rows_of_what_may_have_left_stay_open(ctest_t *test) {
    row_unit_open();
    (void)row_unit_post(1u, EDITORIAL_POST_SCHEDULED_STATE, -3 * ROWS_DAY);
    CHECK(test, row_unit_closed(EDITORIAL_PUB_FAILED_STATE, 0));
    CHECK(test, row_unit_closed(EDITORIAL_PUB_DUE_STATE, -21601));
    CHECK(test, !row_unit_closed(EDITORIAL_PUB_DUE_STATE, -21600));
    CHECK(test, !row_unit_closed(EDITORIAL_PUB_IN_FLIGHT_STATE, -ROWS_DAY));
    CHECK(test, !row_unit_closed(EDITORIAL_PUB_UNKNOWN_STATE, -ROWS_DAY));
    CHECK(test, !row_unit_closed(EDITORIAL_PUB_LIVE_STATE, -ROWS_DAY));
    CHECK(test, !posting_rows_closed(&row_unit_facts, &row_unit_posts.entries[1], NULL));
    CHECK(test, !posting_rows_closed(&row_unit_facts, NULL, NULL));
    (void)row_unit_alert(1u, POSTING_ALERT_POST_MISSED, MISSED_WORDS_LATE);
    CHECK(test, posting_rows_closed(&row_unit_facts, &row_unit_posts.entries[1], NULL));
}

static void t_rows_give_no_step_after_the_start(ctest_t *test) {
    row_unit_open();
    row_unit_missed(1u, MISSED_WORDS_LATE, 60);
    CHECK(test, posting_rows_no_step(&row_unit_facts, &row_unit_alerts.records[1]) == NULL);
    row_unit_missed(1u, MISSED_WORDS_LATE, -60);
    CHECK_EQ_STR(test, posting_rows_no_step(&row_unit_facts, &row_unit_alerts.records[1]), "the event has begun, nothing to do");
    (void)row_unit_alert(1u, POSTING_ALERT_DRAFT_WAIT, 0u);
    CHECK_EQ_STR(test, posting_rows_no_step(&row_unit_facts, &row_unit_alerts.records[1]), "the event has begun, nothing to do");
    (void)row_unit_alert(1u, POSTING_ALERT_POST_GONE, 0u);
    CHECK(test, posting_rows_no_step(&row_unit_facts, &row_unit_alerts.records[1]) == NULL);
}

CTEST_SUITE("posting_view_rows",
            {"of_a_post_end_with_its_event", t_rows_of_a_post_end_with_its_event},
            {"of_other_kinds_stay", t_rows_of_other_kinds_stay},
            {"of_a_switched_off_channel_are_one_line", t_rows_of_a_switched_off_channel_are_one_line},
            {"of_old_posts_stand_for_a_week", t_rows_of_old_posts_stand_for_a_week},
            {"of_what_may_have_left_stay_open", t_rows_of_what_may_have_left_stay_open},
            {"give_no_step_after_the_start", t_rows_give_no_step_after_the_start})
