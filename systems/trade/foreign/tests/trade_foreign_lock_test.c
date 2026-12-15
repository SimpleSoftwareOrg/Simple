#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/trade/foreign/trade_foreign.h"
#include "systems/trade/foreign/trade_foreign_lock.h"

static const ev_entry *const listed[TRADE_FOREIGN_COUNT] = {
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

static void t_the_catalog_lists_the_owner_entries_in_order(ctest_t *test) {
    CHECK_EQ_STR(test, trade_foreign.name, "trade.foreign");
    CHECK_EQ_U64(test, trade_foreign.scope, EV_SCOPE_FOREIGN);
    CHECK_EQ_U64(test, trade_foreign.entry_count, 22);
    CHECK_EQ_U64(test, TRADE_FOREIGN_CALL_REQUEST_5, 61440);
    CHECK_EQ_U64(test, TRADE_FOREIGN_INVOICES_CORRECTED, 61460);
    for (uint16_t index = 0; index < TRADE_FOREIGN_COUNT; index++) {
        CHECK(test, trade_foreign.entries[index] == listed[index]);
        CHECK(test, evcat_entry(&trade_foreign, TRADE_FOREIGN_CALL_REQUEST_5 + index) == listed[index]);
        CHECK_EQ_I64(test, listed[index]->border, EV_EXTERNAL);
    }
    CHECK_EQ_U64(test, TRADE_FOREIGN_INVOICES_LINES_SET, 61461);
    CHECK(test, evcat_entry(&trade_foreign, TRADE_FOREIGN_INVOICES_LINES_SET + 1) == NULL);
}

static void t_the_layout_holds_and_the_lock_matches(ctest_t *test) {
    evcat_report report;
    evcat_lock_report lock;
    CHECK_EQ_I64(test, evcat_check(&trade_foreign, &report), EVCAT_OK);
    CHECK_EQ_I64(test, evcat_lock_check(&trade_foreign, trade_foreign_lock, trade_foreign_lock_len, &lock), EVCAT_LOCK_OK);
    CHECK_EQ_STR(test, lock.expected, "");
}

CTEST_SUITE("trade_foreign_lock",
            {"the_catalog_lists_the_owner_entries_in_order", t_the_catalog_lists_the_owner_entries_in_order},
            {"the_layout_holds_and_the_lock_matches", t_the_layout_holds_and_the_lock_matches})
