#include "systems/trade/mix/tally/src/tally_glue.h"

static void count(tally_saw *state, uint32_t place) {
    if (place < TALLY_KINDS && state->saw[place] < UINT32_MAX) state->saw[place]++;
}

void tally_saw_on_pos_put_category(tally_saw *state, const ev_head *head, const pos_put_category *event) {
    (void)head;
    (void)event;
    count(state, TALLY_POS_PUT_CATEGORY);
}

void tally_saw_on_pos_categories_complete(tally_saw *state, const ev_head *head, const pos_categories_complete *event) {
    (void)head;
    (void)event;
    count(state, TALLY_POS_CATEGORIES_COMPLETE);
}

void tally_saw_on_pos_pull_complete(tally_saw *state, const ev_head *head, const pos_pull_complete *event) {
    (void)head;
    (void)event;
    count(state, TALLY_POS_PULL_COMPLETE);
}

void tally_saw_on_staff_shifts_row_set(tally_saw *state, const ev_head *head, const staff_shift_row *event) {
    (void)head;
    (void)event;
    count(state, TALLY_STAFF_SHIFTS_ROW_SET);
}

void tally_saw_on_staff_shifts_row_dropped(tally_saw *state, const ev_head *head, const staff_row_drop *event) {
    (void)head;
    (void)event;
    count(state, TALLY_STAFF_SHIFTS_ROW_DROPPED);
}

void tally_saw_on_staff_shifts_event_frozen(tally_saw *state, const ev_head *head, const staff_frozen *event) {
    (void)head;
    (void)event;
    count(state, TALLY_STAFF_SHIFTS_EVENT_FROZEN);
}

void tally_saw_on_calendar_event_set(tally_saw *state, const ev_head *head, const calendar_event_set *event) {
    (void)head;
    (void)event;
    count(state, TALLY_CALENDAR_EVENT_SET);
}

void tally_saw_on_calendar_event_removed(tally_saw *state, const ev_head *head, const calendar_drop_event *event) {
    (void)head;
    (void)event;
    count(state, TALLY_CALENDAR_EVENT_REMOVED);
}

void tally_saw_on_calendar_event_series_set(tally_saw *state, const ev_head *head, const calendar_put_event_series *event) {
    (void)head;
    (void)event;
    count(state, TALLY_CALENDAR_EVENT_SERIES_SET);
}

void tally_saw_on_calendar_event_named(tally_saw *state, const ev_head *head, const calendar_put_name *event) {
    (void)head;
    (void)event;
    count(state, TALLY_CALENDAR_EVENT_NAMED);
}

void tally_saw_on_notify_opened(tally_saw *state, const ev_head *head, const notify_opened *event) {
    (void)head;
    (void)event;
    count(state, TALLY_NOTIFY_OPENED);
}

void tally_saw_on_notify_rejected(tally_saw *state, const ev_head *head, const notify_rejected *event) {
    (void)head;
    (void)event;
    count(state, TALLY_NOTIFY_REJECTED);
}

void tally_saw_on_money_sales_night_figures(tally_saw *state, const ev_head *head, const money_sales_night_figures *event) {
    (void)head;
    (void)event;
    count(state, TALLY_MONEY_SALES_NIGHT_FIGURES);
}

void tally_saw_on_invoices_reading_set(tally_saw *state, const ev_head *head, const invoices_reading_set *event) {
    (void)head;
    (void)event;
    count(state, TALLY_INVOICES_READING_SET);
}

void tally_saw_on_invoices_corrected(tally_saw *state, const ev_head *head, const invoices_corrected *event) {
    (void)head;
    (void)event;
    count(state, TALLY_INVOICES_CORRECTED);
}
