#include <stddef.h>
#include <string.h>

#include "systems/trade/mix/tally/src/tally_glue.h"

static void tally_saw_thunk_pos_put_category(void *state, const ev_head *head, const unsigned char *payload) {
    pos_put_category event;
    memcpy(&event, payload, sizeof event);
    tally_saw_on_pos_put_category(state, head, &event);
}

static void tally_saw_thunk_pos_categories_complete(void *state, const ev_head *head, const unsigned char *payload) {
    pos_categories_complete event;
    memcpy(&event, payload, sizeof event);
    tally_saw_on_pos_categories_complete(state, head, &event);
}

static void tally_saw_thunk_pos_pull_complete(void *state, const ev_head *head, const unsigned char *payload) {
    pos_pull_complete event;
    memcpy(&event, payload, sizeof event);
    tally_saw_on_pos_pull_complete(state, head, &event);
}

static void tally_saw_thunk_staff_shifts_row_set(void *state, const ev_head *head, const unsigned char *payload) {
    staff_shift_row event;
    memcpy(&event, payload, sizeof event);
    tally_saw_on_staff_shifts_row_set(state, head, &event);
}

static void tally_saw_thunk_staff_shifts_row_dropped(void *state, const ev_head *head, const unsigned char *payload) {
    staff_row_drop event;
    memcpy(&event, payload, sizeof event);
    tally_saw_on_staff_shifts_row_dropped(state, head, &event);
}

static void tally_saw_thunk_staff_shifts_event_frozen(void *state, const ev_head *head, const unsigned char *payload) {
    staff_frozen event;
    memcpy(&event, payload, sizeof event);
    tally_saw_on_staff_shifts_event_frozen(state, head, &event);
}

static void tally_saw_thunk_calendar_event_set(void *state, const ev_head *head, const unsigned char *payload) {
    calendar_event_set event;
    memcpy(&event, payload, sizeof event);
    tally_saw_on_calendar_event_set(state, head, &event);
}

static void tally_saw_thunk_calendar_event_removed(void *state, const ev_head *head, const unsigned char *payload) {
    calendar_drop_event event;
    memcpy(&event, payload, sizeof event);
    tally_saw_on_calendar_event_removed(state, head, &event);
}

static void tally_saw_thunk_calendar_event_series_set(void *state, const ev_head *head, const unsigned char *payload) {
    calendar_put_event_series event;
    memcpy(&event, payload, sizeof event);
    tally_saw_on_calendar_event_series_set(state, head, &event);
}

static void tally_saw_thunk_calendar_event_named(void *state, const ev_head *head, const unsigned char *payload) {
    calendar_put_name event;
    memcpy(&event, payload, sizeof event);
    tally_saw_on_calendar_event_named(state, head, &event);
}

static void tally_saw_thunk_notify_opened(void *state, const ev_head *head, const unsigned char *payload) {
    notify_opened event;
    memcpy(&event, payload, sizeof event);
    tally_saw_on_notify_opened(state, head, &event);
}

static void tally_saw_thunk_notify_rejected(void *state, const ev_head *head, const unsigned char *payload) {
    notify_rejected event;
    memcpy(&event, payload, sizeof event);
    tally_saw_on_notify_rejected(state, head, &event);
}

static void tally_saw_thunk_money_sales_night_figures(void *state, const ev_head *head, const unsigned char *payload) {
    money_sales_night_figures event;
    memcpy(&event, payload, sizeof event);
    tally_saw_on_money_sales_night_figures(state, head, &event);
}

static void tally_saw_thunk_invoices_reading_set(void *state, const ev_head *head, const unsigned char *payload) {
    invoices_reading_set event;
    memcpy(&event, payload, sizeof event);
    tally_saw_on_invoices_reading_set(state, head, &event);
}

static void tally_saw_thunk_invoices_corrected(void *state, const ev_head *head, const unsigned char *payload) {
    invoices_corrected event;
    memcpy(&event, payload, sizeof event);
    tally_saw_on_invoices_corrected(state, head, &event);
}

static const ev_fold tally_saw_folds[] = {
    {.kind = TRADE_FOREIGN_POS_PUT_CATEGORY, .least = sizeof(pos_put_category), .entry = &pos_put_category_entry, .fold = tally_saw_thunk_pos_put_category},
    {.kind = TRADE_FOREIGN_POS_CATEGORIES_COMPLETE, .least = sizeof(pos_categories_complete), .entry = &pos_categories_complete_entry,
     .fold = tally_saw_thunk_pos_categories_complete},
    {.kind = TRADE_FOREIGN_POS_PULL_COMPLETE, .least = sizeof(pos_pull_complete), .entry = &pos_pull_complete_entry,
     .fold = tally_saw_thunk_pos_pull_complete},
    {.kind = TRADE_FOREIGN_STAFF_SHIFTS_ROW_SET, .least = sizeof(staff_shift_row), .entry = &staff_shifts_row_set_entry,
     .fold = tally_saw_thunk_staff_shifts_row_set},
    {.kind = TRADE_FOREIGN_STAFF_SHIFTS_ROW_DROPPED, .least = sizeof(staff_row_drop), .entry = &staff_shifts_row_dropped_entry,
     .fold = tally_saw_thunk_staff_shifts_row_dropped},
    {.kind = TRADE_FOREIGN_STAFF_SHIFTS_EVENT_FROZEN, .least = sizeof(staff_frozen), .entry = &staff_shifts_event_frozen_entry,
     .fold = tally_saw_thunk_staff_shifts_event_frozen},
    {.kind = TRADE_FOREIGN_CALENDAR_EVENT_SET, .least = sizeof(calendar_event_set), .entry = &calendar_event_set_entry,
     .fold = tally_saw_thunk_calendar_event_set},
    {.kind = TRADE_FOREIGN_CALENDAR_EVENT_REMOVED, .least = sizeof(calendar_drop_event), .entry = &calendar_event_removed_entry,
     .fold = tally_saw_thunk_calendar_event_removed},
    {.kind = TRADE_FOREIGN_CALENDAR_EVENT_SERIES_SET, .least = sizeof(calendar_put_event_series), .entry = &calendar_event_series_set_entry,
     .fold = tally_saw_thunk_calendar_event_series_set},
    {.kind = TRADE_FOREIGN_CALENDAR_EVENT_NAMED, .least = sizeof(calendar_put_name), .entry = &calendar_event_named_entry,
     .fold = tally_saw_thunk_calendar_event_named},
    {.kind = TRADE_FOREIGN_NOTIFY_OPENED, .least = sizeof(notify_opened), .entry = &notify_opened_entry, .fold = tally_saw_thunk_notify_opened},
    {.kind = TRADE_FOREIGN_NOTIFY_REJECTED, .least = sizeof(notify_rejected), .entry = &notify_rejected_entry, .fold = tally_saw_thunk_notify_rejected},
    {.kind = TRADE_FOREIGN_MONEY_SALES_NIGHT_FIGURES, .least = sizeof(money_sales_night_figures), .entry = &money_sales_night_figures_entry,
     .fold = tally_saw_thunk_money_sales_night_figures},
    {.kind = TRADE_FOREIGN_INVOICES_READING_SET, .least = sizeof(invoices_reading_set), .entry = &invoices_reading_set_entry,
     .fold = tally_saw_thunk_invoices_reading_set},
    {.kind = TRADE_FOREIGN_INVOICES_CORRECTED, .least = sizeof(invoices_corrected), .entry = &invoices_corrected_entry,
     .fold = tally_saw_thunk_invoices_corrected},
};

static const ev_selector tally_selectors[] = {
    {.name = "mix.tally", .offset = offsetof(tally_state, saw), .bytes = sizeof(tally_saw),
     .folds = tally_saw_folds, .fold_count = sizeof tally_saw_folds / sizeof tally_saw_folds[0]},
};

const ev_module tally_module = {
    .name = "mix.tally",
    .selectors = tally_selectors,
    .selector_count = sizeof tally_selectors / sizeof tally_selectors[0],
    .state_bytes = sizeof(tally_state),
};
