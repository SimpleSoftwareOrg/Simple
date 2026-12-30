#include <stdint.h>
#include <string.h>

#include "systems/money/shared/money_venue/src/money_venue_glue.h"
#include "systems/money/shared/money_venue/tests/money_venue_bench.h"

static void venue_fold_shifts_more(money_venue_venue *venue, const ev_head *head, const unsigned char *bytes) {
    if (head->kind == MONEY_FOREIGN_STAFF_SHIFTS_ROW_SET) {
        staff_shift_row event;
        memcpy(&event, bytes, sizeof event);
        money_venue_venue_on_shifts_row_set(venue, head, &event);
    } else if (head->kind == MONEY_FOREIGN_STAFF_SHIFTS_ROW_DROPPED) {
        staff_row_drop event;
        memcpy(&event, bytes, sizeof event);
        money_venue_venue_on_shifts_row_dropped(venue, head, &event);
    } else if (head->kind == MONEY_FOREIGN_STAFF_SHIFTS_EVENT_FROZEN) {
        staff_frozen event;
        memcpy(&event, bytes, sizeof event);
        money_venue_venue_on_shifts_event_frozen(venue, head, &event);
    }
}

static void venue_fold_shifts(money_venue_venue *venue, const ev_head *head, const unsigned char *bytes) {
    if (head->kind == MONEY_FOREIGN_STAFF_SHIFTS_POSITION_SET) {
        staff_position event;
        memcpy(&event, bytes, sizeof event);
        money_venue_venue_on_shifts_position_set(venue, head, &event);
    } else if (head->kind == MONEY_FOREIGN_STAFF_SHIFTS_DEFAULTS_SET) {
        staff_defaults event;
        uint32_t fixed = sizeof event;
        memcpy(&event, bytes, fixed);
        money_venue_venue_on_shifts_defaults_set(venue, head, &event, (ev_bytes){bytes + fixed, head->len - fixed, 0});
    } else if (head->kind == MONEY_OWNERS_SET) {
        money_owners_set event;
        uint32_t fixed = sizeof event;
        memcpy(&event, bytes, fixed);
        money_venue_venue_on_owners_set(venue, head, &event, (ev_bytes){bytes + fixed, head->len - fixed, 0});
    } else {
        venue_fold_shifts_more(venue, head, bytes);
    }
}

static void venue_fold_people_more(money_venue_venue *venue, const ev_head *head, const unsigned char *bytes) {
    if (head->kind == MONEY_FOREIGN_PEOPLE_EMAIL_SET) {
        people_email_set event;
        uint32_t fixed = sizeof event;
        memcpy(&event, bytes, fixed);
        money_venue_venue_on_people_email_set(venue, head, &event, (ev_bytes){bytes + fixed, head->len - fixed, 0});
    } else if (head->kind == MONEY_FOREIGN_PEOPLE_REMOVED) {
        people_removed event;
        memcpy(&event, bytes, sizeof event);
        money_venue_venue_on_people_removed(venue, head, &event);
    } else {
        venue_fold_shifts(venue, head, bytes);
    }
}

static void venue_fold_people(money_venue_venue *venue, const ev_head *head, const unsigned char *bytes) {
    if (head->kind == MONEY_FOREIGN_PEOPLE_ADDED) {
        people_added event;
        uint32_t fixed = sizeof event;
        memcpy(&event, bytes, fixed);
        money_venue_venue_on_people_added(venue, head, &event, (ev_bytes){bytes + fixed, head->len - fixed, 0});
    } else if (head->kind == MONEY_FOREIGN_PEOPLE_NAMED) {
        people_named event;
        uint32_t fixed = sizeof event;
        memcpy(&event, bytes, fixed);
        money_venue_venue_on_people_named(venue, head, &event, (ev_bytes){bytes + fixed, head->len - fixed, 0});
    } else {
        venue_fold_people_more(venue, head, bytes);
    }
}

static void venue_fold_cal_more(money_venue_venue *venue, const ev_head *head, const unsigned char *bytes) {
    if (head->kind == MONEY_FOREIGN_CALENDAR_EVENT_SLUGGED) {
        calendar_put_name event;
        uint32_t fixed = sizeof event;
        memcpy(&event, bytes, fixed);
        money_venue_venue_on_calendar_event_slugged(venue, head, &event, (ev_bytes){bytes + fixed, head->len - fixed, 0});
    } else if (head->kind == MONEY_FOREIGN_CALENDAR_EVENT_REMOVED) {
        calendar_drop_event event;
        memcpy(&event, bytes, sizeof event);
        money_venue_venue_on_calendar_event_removed(venue, head, &event);
    } else if (head->kind == MONEY_FOREIGN_CALENDAR_EVENT_SERIES_SET) {
        calendar_put_event_series event;
        memcpy(&event, bytes, sizeof event);
        money_venue_venue_on_calendar_event_series_set(venue, head, &event);
    } else {
        venue_fold_people(venue, head, bytes);
    }
}

void money_venue_bench_fold_direct_at(uint16_t kind, const void *bytes, uint32_t length, int64_t time_us) {
    money_venue_venue *venue = money_venue_bench_state_to_change();
    ev_head head = {.len = length, .kind = kind, .seq = 1, .time_us = time_us};
    const unsigned char *raw = bytes;
    if (kind == MONEY_FOREIGN_CALENDAR_EVENT_SET) {
        calendar_event_set event;
        memcpy(&event, raw, sizeof event);
        money_venue_venue_on_calendar_event_set(venue, &head, &event);
    } else if (kind == MONEY_FOREIGN_CALENDAR_EVENT_NAMED) {
        calendar_put_name event;
        uint32_t fixed = sizeof event;
        memcpy(&event, raw, fixed);
        money_venue_venue_on_calendar_event_named(venue, &head, &event, (ev_bytes){raw + fixed, length - fixed, 0});
    } else {
        venue_fold_cal_more(venue, &head, raw);
    }
}

void money_venue_bench_fold_direct(uint16_t kind, const void *bytes, uint32_t length) {
    money_venue_bench_fold_direct_at(kind, bytes, length, BENCH_NOW * 1000000);
}
