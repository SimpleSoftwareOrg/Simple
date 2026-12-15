#ifndef SYSTEMS_TRADE_MIX_TALLY_SRC_TALLY_GLUE_H
#define SYSTEMS_TRADE_MIX_TALLY_SRC_TALLY_GLUE_H

#include "lib/rt/evcontract/evcontract.h"
#include "systems/trade/foreign/trade_foreign.h"
#include "systems/trade/mix/tally/tally.h"

void tally_saw_on_pos_put_category(tally_saw *state, const ev_head *head, const pos_put_category *event);
void tally_saw_on_pos_categories_complete(tally_saw *state, const ev_head *head, const pos_categories_complete *event);
void tally_saw_on_pos_pull_complete(tally_saw *state, const ev_head *head, const pos_pull_complete *event);
void tally_saw_on_staff_shifts_row_set(tally_saw *state, const ev_head *head, const staff_shift_row *event);
void tally_saw_on_staff_shifts_row_dropped(tally_saw *state, const ev_head *head, const staff_row_drop *event);
void tally_saw_on_staff_shifts_event_frozen(tally_saw *state, const ev_head *head, const staff_frozen *event);
void tally_saw_on_calendar_event_set(tally_saw *state, const ev_head *head, const calendar_event_set *event);
void tally_saw_on_calendar_event_removed(tally_saw *state, const ev_head *head, const calendar_drop_event *event);
void tally_saw_on_calendar_event_series_set(tally_saw *state, const ev_head *head, const calendar_put_event_series *event);
void tally_saw_on_calendar_event_named(tally_saw *state, const ev_head *head, const calendar_put_name *event);
void tally_saw_on_notify_opened(tally_saw *state, const ev_head *head, const notify_opened *event);
void tally_saw_on_notify_rejected(tally_saw *state, const ev_head *head, const notify_rejected *event);
void tally_saw_on_money_sales_night_figures(tally_saw *state, const ev_head *head, const money_sales_night_figures *event);
void tally_saw_on_invoices_reading_set(tally_saw *state, const ev_head *head, const invoices_reading_set *event);
void tally_saw_on_invoices_corrected(tally_saw *state, const ev_head *head, const invoices_corrected *event);

#endif
