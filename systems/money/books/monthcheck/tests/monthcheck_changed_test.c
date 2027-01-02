#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/monthcheck/tests/monthcheck_world.h"

static bool changed(const char *month) {
    monthcheck_inputs inputs = monthcheck_world_inputs();
    return monthcheck_month_changed(&inputs, world_day(month));
}

static bool closed_november(void) {
    return world_clean_month() && world_close("2026-11-01", world_utc("2026-12-09", WORLD_NOON)) &&
           !changed("2026-11-01");
}

static bool november_shift(int32_t pay) {
    return world_shift(&(world_shift_spec){.night = "2026-11-14", .slot = 1, .person = WORLD_PERSON,
                                           .flags = STAFF_ROW_TIMES_FIXED | STAFF_ROW_PAY_FIXED, .pay = pay});
}

static uint32_t invoice_of(const char *tax_day) {
    return monthcheck_world_invoice(&(world_invoice_spec){.state = INVOICES_READ, .kind = INVOICES_KIND_INVOICE,
                                                          .gross = 1, .currency = WORLD_EUR, .tax_day = tax_day,
                                                          .seen_day = "2026-12-12"});
}

static void t_one_cent_of_cash_changes_a_closed_month(ctest_t *test) {
    CHECK(test, closed_november());
    CHECK(test, monthcheck_world_cash("2026-12-01", LEDGER_SHARED_IN, 1) != 0);
    CHECK(test, !changed("2026-11-01"));
    CHECK(test, monthcheck_world_cash("2026-11-30", LEDGER_SHARED_IN, 1) != 0);
    CHECK(test, changed("2026-11-01"));
    CHECK(test, monthcheck_world_cash("2026-11-01", LEDGER_SHARED_OUT, 1) != 0);
    CHECK(test, !changed("2026-11-01"));
}

static void t_one_cent_of_an_invoice_changes_a_closed_month(ctest_t *test) {
    CHECK(test, closed_november());
    CHECK(test, invoice_of("2026-12-01") != 0 && invoice_of("2026-10-31") != 0);
    CHECK(test, !changed("2026-11-01"));
    CHECK(test, invoice_of("2026-11-30") != 0);
    CHECK(test, changed("2026-11-01"));
}

static void t_one_cent_of_receipts_changes_a_closed_month(ctest_t *test) {
    CHECK(test, closed_november());
    CHECK(test, world_receipt("2026-11-14", BOOKS_REGISTER_DOOR, 0, 1));
    CHECK(test, changed("2026-11-01"));
}

static void t_one_cent_of_shift_pay_changes_a_closed_month(ctest_t *test) {
    CHECK(test, closed_november());
    CHECK(test, november_shift(8001));
    CHECK(test, changed("2026-11-01"));
    CHECK(test, november_shift(8000));
    CHECK(test, !changed("2026-11-01"));
}

static void t_the_books_own_figures_do_not_change_a_closed_month(ctest_t *test) {
    books_month_figures before;
    books_month_figures after;
    CHECK(test, closed_november());
    CHECK(test, world_figures("2026-11-01", &before));
    CHECK(test, monthcheck_world_line(1, 1, "2026-11-25", -3000) != 0);
    CHECK(test, world_figures("2026-11-01", &after));
    CHECK_EQ_I64(test, after.bank_net_cents, before.bank_net_cents - 3000);
    CHECK(test, !changed("2026-11-01"));
}

static void t_only_a_closed_month_can_be_changed(ctest_t *test) {
    CHECK(test, world_clean_month());
    CHECK(test, !changed("2026-11-01"));
    CHECK(test, closed_november());
    CHECK(test, monthcheck_world_cash("2026-11-22", LEDGER_SHARED_IN, 700) != 0);
    CHECK(test, changed("2026-11-01"));
    CHECK(test, world_reopen("2026-11-01", world_utc("2026-12-12", WORLD_NOON)));
    CHECK(test, !changed("2026-11-01"));
}

static void t_a_change_of_november_is_no_change_of_another_day(ctest_t *test) {
    CHECK(test, closed_november());
    CHECK(test, monthcheck_world_cash("2026-11-22", LEDGER_SHARED_IN, 700) != 0);
    CHECK(test, changed("2026-11-01"));
    CHECK(test, !changed("2026-10-01"));
    CHECK(test, !changed("2026-12-01"));
    CHECK(test, !changed("2026-11-02"));
}

static void t_a_month_whose_figures_cannot_be_read_is_not_called_changed(ctest_t *test) {
    static monthcheck_list list;
    monthcheck_inputs inputs;
    CHECK(test, closed_november());
    inputs = monthcheck_world_inputs();
    inputs.venue = NULL;
    CHECK(test, !monthcheck_month_changed(&inputs, world_day("2026-11-01")));
    CHECK(test, monthcheck_check(&inputs, world_day("2026-11-01"), world_day("2026-12-10"), &list));
    CHECK_EQ_U64(test, list.closed, 1);
    CHECK_EQ_U64(test, list.changed, 0);
    CHECK_EQ_U64(test, list.items[BOOKS_ITEM_SHIFTS - 1u].state, MONTHCHECK_UNKNOWN);
}

CTEST_SUITE("monthcheck_changed",
            {"one_cent_of_cash_changes_a_closed_month", t_one_cent_of_cash_changes_a_closed_month},
            {"one_cent_of_an_invoice_changes_a_closed_month", t_one_cent_of_an_invoice_changes_a_closed_month},
            {"one_cent_of_receipts_changes_a_closed_month", t_one_cent_of_receipts_changes_a_closed_month},
            {"one_cent_of_shift_pay_changes_a_closed_month", t_one_cent_of_shift_pay_changes_a_closed_month},
            {"the_books_own_figures_do_not_change_a_closed_month",
             t_the_books_own_figures_do_not_change_a_closed_month},
            {"only_a_closed_month_can_be_changed", t_only_a_closed_month_can_be_changed},
            {"a_change_of_november_is_no_change_of_another_day",
             t_a_change_of_november_is_no_change_of_another_day},
            {"a_month_whose_figures_cannot_be_read_is_not_called_changed",
             t_a_month_whose_figures_cannot_be_read_is_not_called_changed})
