#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_alerts/posting_alerts.h"

enum { MISSED_ALERT_DUE = 1800000000, MISSED_ALERT_CHANNEL = 4 };

static posting_alerts_state missed_alert_state;
static char missed_alert_words[512];
static const uint8_t missed_alert_post[EDITORIAL_ID_BYTES] = {0x10, 1};

static ev_head missed_alert_head(uint16_t kind, uint32_t len, int64_t utc) {
    return (ev_head){.kind = kind, .len = len, .time_us = utc == INT64_MIN ? INT64_MIN : utc * 1000000};
}

static void missed_alert_fold(ctest_t *test, ev_head head, const void *payload) {
    CHECK(test, posting_alerts_fold(&missed_alert_state, &head, payload));
}

static void missed_alert_start(ctest_t *test, int64_t utc) {
    ev_started started = {.starts = 1u};
    missed_alert_fold(test, missed_alert_head(EV_KIND_STARTED, sizeof started, utc), &started);
}

static void missed_alert_limit(ctest_t *test, uint32_t limit_s) {
    editorial_missed_limit_set limit = {.limit_s = limit_s};
    missed_alert_fold(test, missed_alert_head(EDITORIAL_MISSED_LIMIT_SET, sizeof limit, MISSED_ALERT_DUE), &limit);
}

static void missed_alert_miss(ctest_t *test, int64_t utc) {
    editorial_post_missed event = {.due_utc = MISSED_ALERT_DUE, .revision = 1u, .channel = MISSED_ALERT_CHANNEL};
    memcpy(event.post_id, missed_alert_post, EDITORIAL_ID_BYTES);
    missed_alert_fold(test, missed_alert_head(EDITORIAL_POST_MISSED, sizeof event, utc), &event);
}

static void missed_alert_open(ctest_t *test, int64_t started_utc) {
    channels_switch_set switched = {.person = 7u, .channel = MISSED_ALERT_CHANNEL, .enabled = 1u};
    posting_alerts_init(&missed_alert_state);
    missed_alert_fold(test, missed_alert_head(CHANNELS_SWITCH_SET, sizeof switched, MISSED_ALERT_DUE - 90000), &switched);
    missed_alert_start(test, started_utc);
}

static void missed_alert_expect(ctest_t *test, const char *reason) {
    posting_view_buf buf = {.data = missed_alert_words, .cap = sizeof missed_alert_words - 1u};
    const posting_alert_record *record = posting_alerts_missed_of(&missed_alert_state, missed_alert_post);
    memset(missed_alert_words, 0, sizeof missed_alert_words);
    CHECK(test, record != NULL);
    if (record == NULL) return;
    CHECK_EQ_I64(test, record->due_utc, MISSED_ALERT_DUE);
    CHECK_EQ_U64(test, record->channel, MISSED_ALERT_CHANNEL);
    posting_alerts_put_reason(&buf, record);
    CHECK_EQ_STR(test, missed_alert_words, reason);
}

static void t_missed_alert_says_why(ctest_t *test) {
    missed_alert_open(test, MISSED_ALERT_DUE - 5000);
    missed_alert_miss(test, MISSED_ALERT_DUE + 21601);
    missed_alert_expect(test, "it was more than 6 h late");
    missed_alert_open(test, MISSED_ALERT_DUE + 21600);
    missed_alert_miss(test, MISSED_ALERT_DUE + 21601);
    missed_alert_expect(test, "it was more than 6 h late");
    missed_alert_open(test, MISSED_ALERT_DUE + 21601);
    missed_alert_miss(test, MISSED_ALERT_DUE + 21602);
    missed_alert_expect(test, "the server was not running; it was more than 6 h late");
    missed_alert_open(test, INT64_MIN);
    missed_alert_miss(test, MISSED_ALERT_DUE + 21602);
    missed_alert_expect(test, "it was more than 6 h late");
}

static void t_missed_alert_names_the_limit_that_is_set(ctest_t *test) {
    missed_alert_open(test, MISSED_ALERT_DUE - 5000);
    missed_alert_limit(test, 5400u);
    missed_alert_miss(test, MISSED_ALERT_DUE + 5401);
    missed_alert_expect(test, "it was more than 90 min late");
    missed_alert_open(test, MISSED_ALERT_DUE - 5000);
    missed_alert_limit(test, 61u);
    missed_alert_limit(test, 59u);
    missed_alert_miss(test, MISSED_ALERT_DUE + 62);
    missed_alert_expect(test, "it was more than 61 s late");
    CHECK_EQ_U64(test, missed_alert_state.unapplied, 1u);
}

static void t_missed_alert_ends_when_a_person_acts(ctest_t *test) {
    editorial_post_scheduled again = {.due_utc = MISSED_ALERT_DUE + 90000, .revision = 1u, .channel = 4u};
    editorial_post_withdrawn withdrawn = {.revision = 1u, .actor = 2u, .person = 7u};
    memcpy(again.post_id, missed_alert_post, EDITORIAL_ID_BYTES);
    memcpy(withdrawn.post_id, missed_alert_post, EDITORIAL_ID_BYTES);
    missed_alert_open(test, MISSED_ALERT_DUE - 5000);
    missed_alert_miss(test, MISSED_ALERT_DUE + 21601);
    CHECK_EQ_U64(test, posting_alerts_active(&missed_alert_state), 1u);
    missed_alert_fold(test, missed_alert_head(EDITORIAL_POST_SCHEDULED, sizeof again, MISSED_ALERT_DUE + 30000), &again);
    CHECK_EQ_U64(test, posting_alerts_active(&missed_alert_state), 0u);
    missed_alert_miss(test, MISSED_ALERT_DUE + 200000);
    CHECK_EQ_U64(test, posting_alerts_active(&missed_alert_state), 1u);
    missed_alert_fold(test, missed_alert_head(EDITORIAL_POST_WITHDRAWN, sizeof withdrawn, MISSED_ALERT_DUE + 200001), &withdrawn);
    CHECK_EQ_U64(test, posting_alerts_active(&missed_alert_state), 0u);
}

static void t_missed_alert_ends_when_a_person_put_it_online(ctest_t *test) {
    editorial_post_scheduled planned = {.due_utc = MISSED_ALERT_DUE, .revision = 1u, .channel = MISSED_ALERT_CHANNEL};
    editorial_pub_due due = {.pub_id = {2}, .due_utc = MISSED_ALERT_DUE, .revision = 1u, .channel = MISSED_ALERT_CHANNEL, .mode = EDITORIAL_MODE_API};
    editorial_pub_live live = {.pub_id = {1}, .live_utc = MISSED_ALERT_DUE + 21700, .person = 7u, .channel = MISSED_ALERT_CHANNEL,
                               .actor = EDITORIAL_PUB_ACTOR_PERSON};
    memcpy(planned.post_id, missed_alert_post, EDITORIAL_ID_BYTES);
    memcpy(due.post_id, missed_alert_post, EDITORIAL_ID_BYTES);
    missed_alert_open(test, MISSED_ALERT_DUE - 5000);
    missed_alert_fold(test, missed_alert_head(EDITORIAL_POST_SCHEDULED, sizeof planned, MISSED_ALERT_DUE - 4000), &planned);
    missed_alert_fold(test, missed_alert_head(EDITORIAL_PUB_DUE, sizeof due, MISSED_ALERT_DUE), &due);
    missed_alert_miss(test, MISSED_ALERT_DUE + 21601);
    missed_alert_fold(test, missed_alert_head(EDITORIAL_PUB_LIVE, sizeof live, MISSED_ALERT_DUE + 21700), &live);
    CHECK_EQ_U64(test, posting_alerts_active(&missed_alert_state), 1u);
    live.pub_id[0] = 2u;
    missed_alert_fold(test, missed_alert_head(EDITORIAL_PUB_LIVE, sizeof live, MISSED_ALERT_DUE + 21700), &live);
    CHECK_EQ_U64(test, posting_alerts_active(&missed_alert_state), 0u);
}

static void t_missed_alert_ignores_a_broken_event(ctest_t *test) {
    editorial_post_missed event = {.due_utc = MISSED_ALERT_DUE, .revision = 1u, .channel = MISSED_ALERT_CHANNEL};
    missed_alert_open(test, MISSED_ALERT_DUE - 5000);
    missed_alert_fold(test, missed_alert_head(EDITORIAL_POST_MISSED, sizeof event, MISSED_ALERT_DUE + 30000), &event);
    memcpy(event.post_id, missed_alert_post, EDITORIAL_ID_BYTES);
    event.channel = 17u;
    missed_alert_fold(test, missed_alert_head(EDITORIAL_POST_MISSED, sizeof event, MISSED_ALERT_DUE + 30000), &event);
    CHECK_EQ_U64(test, posting_alerts_active(&missed_alert_state), 0u);
    CHECK_EQ_U64(test, missed_alert_state.unapplied, 2u);
}

static void t_missed_alert_follows_the_switch(ctest_t *test) {
    channels_switch_set event = {.person = 7u, .channel = 16u, .enabled = 1u};
    missed_alert_open(test, MISSED_ALERT_DUE);
    CHECK(test, posting_alerts_switched_off(&missed_alert_state, 16u));
    missed_alert_fold(test, missed_alert_head(CHANNELS_SWITCH_SET, sizeof event, MISSED_ALERT_DUE), &event);
    CHECK(test, !posting_alerts_switched_off(&missed_alert_state, 16u));
    CHECK(test, posting_alerts_switched_off(&missed_alert_state, 1u));
    event.enabled = 0u;
    missed_alert_fold(test, missed_alert_head(CHANNELS_SWITCH_SET, sizeof event, MISSED_ALERT_DUE), &event);
    CHECK(test, posting_alerts_switched_off(&missed_alert_state, 16u));
    CHECK_EQ_U64(test, posting_alerts_active(&missed_alert_state), 0u);
}

static void missed_alert_put(uint32_t slot, uint8_t kind, int64_t last_us) {
    posting_alert_record *record = &missed_alert_state.records[slot];
    *record = (posting_alert_record){.last_us = last_us, .channel = MISSED_ALERT_CHANNEL, .kind = kind, .active = 1u};
    memcpy(record->post_id, missed_alert_post, EDITORIAL_ID_BYTES);
}

static void t_missed_alert_finds_what_a_view_asks_for(ctest_t *test) {
    uint8_t other[EDITORIAL_ID_BYTES] = {9u};
    memset(&missed_alert_state, 0, sizeof missed_alert_state);
    CHECK(test, posting_alerts_after_live(&missed_alert_state, missed_alert_post) == NULL);
    missed_alert_put(1u, POSTING_ALERT_REJECTED_AFTER, 1);
    CHECK(test, posting_alerts_after_live(&missed_alert_state, missed_alert_post) == &missed_alert_state.records[1]);
    missed_alert_put(2u, POSTING_ALERT_POST_GONE, 1);
    CHECK(test, posting_alerts_after_live(&missed_alert_state, missed_alert_post) == &missed_alert_state.records[2]);
    CHECK(test, posting_alerts_desk_of(&missed_alert_state, missed_alert_post) == NULL);
    missed_alert_put(3u, POSTING_ALERT_DESK_STOPPED, 5);
    missed_alert_put(4u, POSTING_ALERT_DESK_STOPPED, 7);
    missed_alert_put(5u, POSTING_ALERT_DESK_STOPPED, 6);
    CHECK(test, posting_alerts_desk_of(&missed_alert_state, missed_alert_post) == &missed_alert_state.records[4]);
    CHECK(test, posting_alerts_desk_of(&missed_alert_state, other) == NULL);
    CHECK(test, posting_alerts_stop_of(&missed_alert_state, MISSED_ALERT_CHANNEL) == NULL);
    missed_alert_put(6u, POSTING_ALERT_REFRESH_FAILED, 1);
    CHECK(test, posting_alerts_stop_of(&missed_alert_state, MISSED_ALERT_CHANNEL) == &missed_alert_state.records[6]);
    CHECK(test, posting_alerts_stop_of(&missed_alert_state, MISSED_ALERT_CHANNEL + 1u) == NULL);
}

CTEST_SUITE("posting_alerts_missed",
            {"finds_what_a_view_asks_for", t_missed_alert_finds_what_a_view_asks_for},
            {"says_why", t_missed_alert_says_why},
            {"names_the_limit_that_is_set", t_missed_alert_names_the_limit_that_is_set},
            {"ends_when_a_person_acts", t_missed_alert_ends_when_a_person_acts},
            {"ends_when_a_person_put_it_online", t_missed_alert_ends_when_a_person_put_it_online},
            {"ignores_a_broken_event", t_missed_alert_ignores_a_broken_event},
            {"follows_the_switch", t_missed_alert_follows_the_switch})
