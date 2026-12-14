#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "tools/convert/money/old/old_money.h"

static void t_sales_kinds_and_layouts_match_the_old(ctest_t *test) {
    CHECK_EQ_U64(test, OLD_SALES_PUT_RECEIPT, 1280);
    CHECK_EQ_U64(test, OLD_SALES_PUT_TAKEN_UP_TO, 1282);
    CHECK_EQ_U64(test, OLD_SALES_RECEIPT_SET, 1344);
    CHECK_EQ_U64(test, OLD_SALES_NIGHT_TOTALS_SET, 1345);
    CHECK_EQ_U64(test, OLD_SALES_NIGHT_TOTALS_DROPPED, 1346);
    CHECK_EQ_U64(test, OLD_SALES_TAKEN_UP_TO, 1347);
    CHECK_EQ_U64(test, OLD_SALES_REJECTED, 1348);
    CHECK_EQ_U64(test, sizeof(old_sales_receipt_t), 40);
    CHECK_EQ_U64(test, offsetof(old_sales_receipt_t, complete_utc), 8);
    CHECK_EQ_U64(test, offsetof(old_sales_receipt_t, cash_cents), 16);
    CHECK_EQ_U64(test, offsetof(old_sales_receipt_t, tip_cents), 28);
    CHECK_EQ_U64(test, offsetof(old_sales_receipt_t, reg), 32);
    CHECK_EQ_U64(test, offsetof(old_sales_receipt_t, kind), 34);
    CHECK_EQ_U64(test, sizeof(old_sales_night_totals_t), 24);
    CHECK_EQ_U64(test, offsetof(old_sales_night_totals_t, bar_cents), 8);
    CHECK_EQ_U64(test, offsetof(old_sales_night_totals_t, door_cents), 16);
    CHECK_EQ_U64(test, sizeof(old_sales_taken_up_to_t), 8);
    CHECK_EQ_U64(test, sizeof(old_sales_rejected_t), 16);
    CHECK_EQ_U64(test, offsetof(old_sales_rejected_t, command), 8);
    CHECK_EQ_U64(test, offsetof(old_sales_rejected_t, reason), 10);
}

static void t_forecast_kinds_and_layouts_match_the_old(ctest_t *test) {
    CHECK_EQ_U64(test, OLD_FORECAST_PUT, 1296);
    CHECK_EQ_U64(test, OLD_FORECAST_DROP, 1297);
    CHECK_EQ_U64(test, OLD_FORECAST_SET, 1360);
    CHECK_EQ_U64(test, OLD_FORECAST_CLEARED, 1361);
    CHECK_EQ_U64(test, OLD_FORECAST_REJECTED, 1362);
    CHECK_EQ_U64(test, sizeof(old_forecast_t), 56);
    CHECK_EQ_U64(test, offsetof(old_forecast_t, has), 4);
    CHECK_EQ_U64(test, offsetof(old_forecast_t, source), 5);
    CHECK_EQ_U64(test, offsetof(old_forecast_t, made_utc), 8);
    CHECK_EQ_U64(test, offsetof(old_forecast_t, low_cents), 16);
    CHECK_EQ_U64(test, offsetof(old_forecast_t, expected_cents), 24);
    CHECK_EQ_U64(test, offsetof(old_forecast_t, high_cents), 32);
    CHECK_EQ_U64(test, offsetof(old_forecast_t, bar_cents), 40);
    CHECK_EQ_U64(test, offsetof(old_forecast_t, door_cents), 48);
    CHECK_EQ_U64(test, sizeof(old_forecast_night_id_t), 8);
    CHECK_EQ_U64(test, sizeof(old_forecast_rejected_t), 8);
    CHECK_EQ_U64(test, offsetof(old_forecast_rejected_t, command), 4);
    CHECK_EQ_U64(test, offsetof(old_forecast_rejected_t, reason), 6);
}

static void t_ledger_kinds_and_entries_match_the_old(ctest_t *test) {
    CHECK_EQ_U64(test, OLD_LEDGER_ADD_ENTRY, 1312);
    CHECK_EQ_U64(test, OLD_LEDGER_PUT_IMPORTED_COUNT, 1317);
    CHECK_EQ_U64(test, OLD_LEDGER_ENTRY_ADDED, 1376);
    CHECK_EQ_U64(test, OLD_LEDGER_TEXT_SET, 1377);
    CHECK_EQ_U64(test, OLD_LEDGER_ENTRY_VOIDED, 1378);
    CHECK_EQ_U64(test, OLD_LEDGER_COUNT_RECORDED, 1379);
    CHECK_EQ_U64(test, OLD_LEDGER_REJECTED, 1380);
    CHECK_EQ_U64(test, OLD_LEDGER_TEXT_ENTRY_NOTE, 1);
    CHECK_EQ_U64(test, OLD_LEDGER_TEXT_COUNT_NOTE, 2);
    CHECK_EQ_U64(test, sizeof(old_ledger_entry_t), 72);
    CHECK_EQ_U64(test, offsetof(old_ledger_entry_t, recorded_utc), 16);
    CHECK_EQ_U64(test, offsetof(old_ledger_entry_t, import_key), 24);
    CHECK_EQ_U64(test, offsetof(old_ledger_entry_t, replaces), 28);
    CHECK_EQ_U64(test, offsetof(old_ledger_entry_t, direction), 32);
    CHECK_EQ_U64(test, offsetof(old_ledger_entry_t, till), 35);
    CHECK_EQ_U64(test, offsetof(old_ledger_entry_t, flags), 36);
    CHECK_EQ_U64(test, offsetof(old_ledger_entry_t, reserved), 37);
    CHECK_EQ_U64(test, offsetof(old_ledger_entry_t, note_len), 38);
    CHECK_EQ_U64(test, offsetof(old_ledger_entry_t, counterparty), 40);
    CHECK_EQ_U64(test, OLD_LEDGER_COUNTERPARTY_BYTES, 32);
}

static void t_ledger_voids_counts_and_rejections_match_the_old(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(old_ledger_void_t), 72);
    CHECK_EQ_U64(test, offsetof(old_ledger_void_t, voided_utc), 8);
    CHECK_EQ_U64(test, offsetof(old_ledger_void_t, number), 16);
    CHECK_EQ_U64(test, offsetof(old_ledger_void_t, reason_len), 19);
    CHECK_EQ_U64(test, offsetof(old_ledger_void_t, reason), 20);
    CHECK_EQ_U64(test, sizeof(old_ledger_count_t), 72);
    CHECK_EQ_U64(test, offsetof(old_ledger_count_t, counted_utc), 16);
    CHECK_EQ_U64(test, offsetof(old_ledger_count_t, book_cents), 24);
    CHECK_EQ_U64(test, offsetof(old_ledger_count_t, correction_entry), 36);
    CHECK_EQ_U64(test, offsetof(old_ledger_count_t, coins_cents), 40);
    CHECK_EQ_U64(test, offsetof(old_ledger_count_t, pieces), 44);
    CHECK_EQ_U64(test, offsetof(old_ledger_count_t, flags), 62);
    CHECK_EQ_U64(test, offsetof(old_ledger_count_t, note_len), 64);
    CHECK_EQ_U64(test, offsetof(old_ledger_count_t, reserved2), 66);
    CHECK_EQ_U64(test, sizeof(old_ledger_rejected_t), 16);
    CHECK_EQ_U64(test, offsetof(old_ledger_rejected_t, command), 8);
    CHECK_EQ_U64(test, offsetof(old_ledger_rejected_t, field), 11);
    CHECK_EQ_U64(test, offsetof(old_ledger_rejected_t, import_key), 12);
    CHECK_EQ_U64(test, OLD_LEDGER_DENOMINATIONS, 9);
}

CTEST_SUITE("money_convert_layout", {"sales_kinds_and_layouts_match_the_old", t_sales_kinds_and_layouts_match_the_old},
            {"forecast_kinds_and_layouts_match_the_old", t_forecast_kinds_and_layouts_match_the_old},
            {"ledger_kinds_and_entries_match_the_old", t_ledger_kinds_and_entries_match_the_old},
            {"ledger_voids_counts_and_rejections_match_the_old", t_ledger_voids_counts_and_rejections_match_the_old})
