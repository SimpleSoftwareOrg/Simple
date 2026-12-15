#include <stddef.h>
#include <string.h>

#include "systems/trade/supply/supply_staff/src/supply_staff_part.h"

static void supply_staff_book_thunk_row_set(void *state, const ev_head *head, const unsigned char *payload) {
    staff_shift_row event;
    memcpy(&event, payload, sizeof event);
    supply_staff_book_on_row_set(state, head, &event);
}

static void supply_staff_book_thunk_row_dropped(void *state, const ev_head *head, const unsigned char *payload) {
    staff_row_drop event;
    memcpy(&event, payload, sizeof event);
    supply_staff_book_on_row_dropped(state, head, &event);
}

static void supply_staff_book_thunk_frozen(void *state, const ev_head *head, const unsigned char *payload) {
    staff_frozen event;
    memcpy(&event, payload, sizeof event);
    supply_staff_book_on_frozen(state, head, &event);
}

static void supply_staff_book_thunk_event_set(void *state, const ev_head *head, const unsigned char *payload) {
    calendar_event_set event;
    memcpy(&event, payload, sizeof event);
    supply_staff_book_on_event_set(state, head, &event);
}

static void supply_staff_book_thunk_event_removed(void *state, const ev_head *head, const unsigned char *payload) {
    calendar_drop_event event;
    memcpy(&event, payload, sizeof event);
    supply_staff_book_on_event_removed(state, head, &event);
}

static const ev_fold supply_staff_book_folds[] = {
    {.kind = TRADE_FOREIGN_STAFF_SHIFTS_ROW_SET, .least = sizeof(staff_shift_row), .entry = &staff_shifts_row_set_entry,
     .fold = supply_staff_book_thunk_row_set},
    {.kind = TRADE_FOREIGN_STAFF_SHIFTS_ROW_DROPPED, .least = sizeof(staff_row_drop), .entry = &staff_shifts_row_dropped_entry,
     .fold = supply_staff_book_thunk_row_dropped},
    {.kind = TRADE_FOREIGN_STAFF_SHIFTS_EVENT_FROZEN, .least = sizeof(staff_frozen), .entry = &staff_shifts_event_frozen_entry,
     .fold = supply_staff_book_thunk_frozen},
    {.kind = TRADE_FOREIGN_CALENDAR_EVENT_SET, .least = sizeof(calendar_event_set), .entry = &calendar_event_set_entry,
     .fold = supply_staff_book_thunk_event_set},
    {.kind = TRADE_FOREIGN_CALENDAR_EVENT_REMOVED, .least = sizeof(calendar_drop_event), .entry = &calendar_event_removed_entry,
     .fold = supply_staff_book_thunk_event_removed},
};

static const ev_selector supply_staff_selectors[] = {
    {.name = "supply.staff", .offset = offsetof(supply_staff_state, book), .bytes = sizeof(supply_staff_book),
     .folds = supply_staff_book_folds, .fold_count = sizeof supply_staff_book_folds / sizeof supply_staff_book_folds[0]},
};

const ev_module supply_staff_module = {
    .name = "supply.staff",
    .selectors = supply_staff_selectors,
    .selector_count = sizeof supply_staff_selectors / sizeof supply_staff_selectors[0],
    .state_bytes = sizeof(supply_staff_state),
};
