#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_alerts/posting_alerts.h"
#include "systems/posting/foreign/posting_foreign.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"

enum {
    WEEK_LATE_NOW_S = 1800230400,
    WEEK_LATE_HOUR_S = 3600,
    WEEK_LATE_START_A = 1800316800,
    WEEK_LATE_START_B = 1800403200,
    WEEK_LATE_START_C = 1800489600,
    WEEK_LATE_ROOM_TAIL = 32
};

static const int64_t WEEK_LATE_BASE_US = INT64_C(1800230400) * 1000000;
static const uint8_t week_late_post_id[EDITORIAL_ID_BYTES] = {0x70};

static posting_alerts_state week_late_state;
static int64_t week_late_now_us;
static unsigned char week_late_room[sizeof(editorial_post_drafted) + WEEK_LATE_ROOM_TAIL];
static unsigned char week_late_name_room[sizeof(calendar_put_name) + WEEK_LATE_ROOM_TAIL];

static void week_late_id(uint16_t num, uint8_t out[WEEK_WATCH_ID_BYTES]) {
    memset(out, 0, WEEK_WATCH_ID_BYTES);
    out[0] = 0x50u;
    out[14] = (uint8_t)(num >> 8);
    out[15] = (uint8_t)(num & UINT8_MAX);
}

static bool week_late_event(uint16_t num, int64_t start_utc, int64_t end_utc, uint64_t source) {
    calendar_event_set event = {.start_utc = start_utc, .end_utc = end_utc, .brand = 1u, .status = 1u};
    week_late_id(num, event.event_id);
    ev_head head = {.kind = POSTING_FOREIGN_CALENDAR_EVENT_SET, .len = sizeof event, .seq = 1, .cause = source,
                    .time_us = week_late_now_us};
    return posting_alerts_fold(&week_late_state, &head, &event);
}

static bool week_late_name(uint16_t num, const char *text, uint16_t len, uint64_t source) {
    calendar_put_name event = {.text_bytes = len};
    week_late_id(num, event.event_id);
    if (len > WEEK_LATE_ROOM_TAIL) return false;
    memcpy(week_late_name_room, &event, sizeof event);
    memcpy(week_late_name_room + sizeof event, text, len);
    ev_head head = {.kind = POSTING_FOREIGN_CALENDAR_EVENT_NAMED, .len = (uint32_t)(sizeof event + len), .seq = 1,
                    .cause = source, .time_us = week_late_now_us};
    return posting_alerts_fold(&week_late_state, &head, week_late_name_room);
}

static bool week_late_post(const char *text, uint16_t len, int64_t start_utc) {
    editorial_post_drafted draft = {.event_start_utc = start_utc, .revision = 1u, .channel = 1u, .brand = 1u,
                                    .origin = EDITORIAL_ORIGIN_PERSON, .text_bytes = len};
    memcpy(draft.post_id, week_late_post_id, EDITORIAL_ID_BYTES);
    posting_approval_mark_no_event(draft.event_id);
    if (len > WEEK_LATE_ROOM_TAIL) return false;
    memcpy(week_late_room, &draft, sizeof draft);
    memcpy(week_late_room + sizeof draft, text, len);
    ev_head head = {.kind = EDITORIAL_POST_DRAFTED, .len = (uint32_t)(sizeof draft + len), .seq = 1,
                    .time_us = week_late_now_us};
    return posting_alerts_fold(&week_late_state, &head, week_late_room);
}

static bool week_late_approve(void) {
    editorial_post_approved event = {.revision = 1u, .person = 1u};
    memcpy(event.post_id, week_late_post_id, EDITORIAL_ID_BYTES);
    ev_head head = {.kind = EDITORIAL_POST_APPROVED, .len = sizeof event, .seq = 1, .time_us = week_late_now_us};
    return posting_alerts_fold(&week_late_state, &head, &event);
}

static uint32_t week_late_count(void) {
    uint32_t count = 0;
    for (uint32_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) {
        const posting_alert_record *record = &week_late_state.records[slot];
        if (record->active != 0u && record->kind == POSTING_ALERT_WEEK_CHANGED) count += 1u;
    }
    return count;
}

static const posting_alert_record *week_late_row(void) {
    for (uint32_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) {
        const posting_alert_record *record = &week_late_state.records[slot];
        if (record->active != 0u && record->kind == POSTING_ALERT_WEEK_CHANGED) return record;
    }
    return NULL;
}

static const week_watch_event *week_late_find(uint16_t num) {
    uint8_t event_id[WEEK_WATCH_ID_BYTES];
    week_late_id(num, event_id);
    for (uint32_t index = 0; index < WEEK_WATCH_EVENTS; index++) {
        const week_watch_event *event = &week_late_state.week.events[index];
        if (event->has_core == 0u && event->name_len == 0u) continue;
        if (memcmp(event->event_id, event_id, WEEK_WATCH_ID_BYTES) == 0) return event;
    }
    return NULL;
}

static void week_late_start_post(ctest_t *test) {
    posting_alerts_init(&week_late_state);
    week_late_now_us = WEEK_LATE_BASE_US;
    CHECK(test, week_late_event(1u, WEEK_LATE_START_A, WEEK_LATE_START_A + WEEK_LATE_HOUR_S, 5u));
    CHECK(test, week_late_name(1u, "Original", 8u, 5u));
    CHECK(test, week_late_post("Hello", 5u, WEEK_LATE_NOW_S));
    CHECK(test, week_late_approve());
    CHECK_EQ_U64(test, week_late_count(), 0u);
}

static void t_week_late_newer_fact_rows(ctest_t *test) {
    week_late_start_post(test);
    week_late_now_us = WEEK_LATE_BASE_US + 1000000;
    CHECK(test, week_late_event(1u, WEEK_LATE_START_B, WEEK_LATE_START_B + WEEK_LATE_HOUR_S, 7u));
    const posting_alert_record *row = week_late_row();
    CHECK(test, row != NULL);
    CHECK_EQ_U64(test, week_late_count(), 1u);
    if (row != NULL) CHECK_EQ_I64(test, row->last_us, WEEK_LATE_BASE_US + 1000000);
    const week_watch_event *held = week_late_find(1u);
    CHECK(test, held != NULL);
    if (held != NULL) CHECK_EQ_I64(test, held->start_utc, WEEK_LATE_START_B);
}

static void t_week_late_older_fact_keeps_the_row(ctest_t *test) {
    week_late_start_post(test);
    week_late_now_us = WEEK_LATE_BASE_US + 1000000;
    CHECK(test, week_late_event(1u, WEEK_LATE_START_B, WEEK_LATE_START_B + WEEK_LATE_HOUR_S, 7u));
    week_late_now_us = WEEK_LATE_BASE_US + 2000000;
    CHECK(test, week_late_event(1u, WEEK_LATE_START_C, WEEK_LATE_START_C + WEEK_LATE_HOUR_S, 6u));
    const posting_alert_record *row = week_late_row();
    CHECK(test, row != NULL);
    CHECK_EQ_U64(test, week_late_count(), 1u);
    if (row != NULL) {
        CHECK_EQ_U64(test, row->count, 1u);
        CHECK_EQ_I64(test, row->last_us, WEEK_LATE_BASE_US + 1000000);
    }
}

static void t_week_late_older_fact_alone_after_as_written_gives_no_row(ctest_t *test) {
    week_late_start_post(test);
    week_late_now_us = WEEK_LATE_BASE_US + 1000000;
    CHECK(test, week_late_event(1u, WEEK_LATE_START_C, WEEK_LATE_START_C + WEEK_LATE_HOUR_S, 4u));
    CHECK(test, week_late_name(1u, "Stale", 5u, 4u));
    CHECK_EQ_U64(test, week_late_count(), 0u);
    const week_watch_event *held = week_late_find(1u);
    CHECK(test, held != NULL);
    if (held != NULL) {
        CHECK_EQ_I64(test, held->start_utc, WEEK_LATE_START_A);
        CHECK_EQ_U64(test, held->name_len, 8u);
        CHECK_EQ_MEM(test, held->name, held->name_len, "Original", 8u);
    }
}

static void t_week_late_an_over_event_goes_first(ctest_t *test) {
    posting_alerts_init(&week_late_state);
    week_late_now_us = WEEK_LATE_BASE_US;
    int64_t now_utc = WEEK_LATE_NOW_S;
    CHECK(test, week_late_event(1u, now_utc - 2 * WEEK_LATE_HOUR_S, now_utc - WEEK_LATE_HOUR_S, 1u));
    for (uint32_t num = 2u; num <= WEEK_WATCH_EVENTS; num++) {
        int64_t start_utc = now_utc + (int64_t)(num - 1u) * WEEK_LATE_HOUR_S;
        CHECK(test, week_late_event((uint16_t)num, start_utc, start_utc + WEEK_LATE_HOUR_S, num));
    }
    int64_t start_utc = now_utc + WEEK_LATE_HOUR_S + 1800;
    CHECK(test, week_late_event(WEEK_WATCH_EVENTS + 1, start_utc, start_utc + WEEK_LATE_HOUR_S, WEEK_WATCH_EVENTS + 1));
    CHECK(test, week_late_find(1u) == NULL);
    CHECK(test, week_late_find(WEEK_WATCH_EVENTS + 1) != NULL);
    CHECK(test, week_late_find(WEEK_WATCH_EVENTS) != NULL);
}

static void t_week_late_a_new_farthest_event_gets_no_seat(ctest_t *test) {
    posting_alerts_init(&week_late_state);
    week_late_now_us = WEEK_LATE_BASE_US;
    for (uint32_t num = 1u; num <= WEEK_WATCH_EVENTS; num++) {
        int64_t start_utc = (int64_t)WEEK_LATE_NOW_S + (int64_t)num * WEEK_LATE_HOUR_S;
        CHECK(test, week_late_event((uint16_t)num, start_utc, start_utc + WEEK_LATE_HOUR_S, num));
    }
    int64_t start_utc = (int64_t)WEEK_LATE_NOW_S + (int64_t)(WEEK_WATCH_EVENTS + 1) * WEEK_LATE_HOUR_S;
    CHECK(test, week_late_event(WEEK_WATCH_EVENTS + 1, start_utc, start_utc + WEEK_LATE_HOUR_S, WEEK_WATCH_EVENTS + 1));
    CHECK(test, week_late_find(WEEK_WATCH_EVENTS + 1) == NULL);
    CHECK(test, week_late_find(1u) != NULL);
    CHECK(test, week_late_find(WEEK_WATCH_EVENTS) != NULL);
    CHECK_EQ_U64(test, week_late_state.week.events_lost, 1u);
}

CTEST_SUITE("posting_alerts_week_watch",
            {"a_newer_fact_rows", t_week_late_newer_fact_rows},
            {"an_older_fact_keeps_the_row", t_week_late_older_fact_keeps_the_row},
            {"an_older_fact_alone_after_as_written_gives_no_row",
             t_week_late_older_fact_alone_after_as_written_gives_no_row},
            {"an_over_event_goes_first", t_week_late_an_over_event_goes_first},
            {"a_new_farthest_event_gets_no_seat", t_week_late_a_new_farthest_event_gets_no_seat})
