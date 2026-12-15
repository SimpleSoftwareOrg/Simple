#include "systems/trade/foreign/trade_foreign.h"

static const ev_entry *const trade_foreign_entries[] = {
    &call_request_5_entry,
    &endpoints_verdict_entry,
    &money_sales_receipt_set_entry,
    &pos_put_item_entry,
    &pos_put_item_name_entry,
    &pos_put_category_entry,
    &pos_put_category_name_entry,
    &pos_categories_complete_entry,
    &pos_pull_complete_entry,
    &staff_shifts_row_set_entry,
    &staff_shifts_row_dropped_entry,
    &staff_shifts_event_frozen_entry,
    &calendar_event_set_entry,
    &calendar_event_removed_entry,
    &calendar_event_series_set_entry,
    &calendar_event_named_entry,
    &notify_opened_entry,
    &notify_rejected_entry,
    &money_sales_night_figures_entry,
    &invoices_reading_set_entry,
    &invoices_corrected_entry,
    &invoices_lines_set_entry,
};

const ev_catalog trade_foreign = {
    .name = "trade.foreign",
    .scope = EV_SCOPE_FOREIGN,
    .entries = trade_foreign_entries,
    .entry_count = sizeof trade_foreign_entries / sizeof trade_foreign_entries[0],
};
