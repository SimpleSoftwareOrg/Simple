#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/trade/supply/supply_keep/tests/supply_keep_kit.h"

enum { DAY = 20820 };

static const char first_eik[] = "175000001";
static const kit_article bottle = {.eik = first_eik, .code = "B-07", .unit = SUPPLY_UNIT_ML, .pack_milli = 700000};
static const kit_article crate = {.eik = first_eik, .code = "C-24", .unit = SUPPLY_UNIT_PIECE, .pack_milli = 24000};

static int32_t latest_cents(const char *code) {
    const supply_price *price = supply_book_price_on(kit_find(first_eik, code), DAY + 1000);
    return price == NULL ? -1 : price->net_pack_cents;
}

static void t_the_module_is_pinned(ctest_t *test) {
    const ev_selector *selector = &supply_keep_module.selectors[0];
    CHECK_EQ_STR(test, supply_keep_module.name, "supply.keep");
    CHECK_EQ_STR(test, selector->name, "supply.book");
    CHECK_EQ_U64(test, supply_keep_module.state_bytes, 368928);
    CHECK_EQ_U64(test, selector->fold_count, 4);
    CHECK_EQ_U64(test, selector->folds[0].kind, SUPPLY_SUPPLIER_SET);
    CHECK_EQ_U64(test, selector->folds[2].kind, SUPPLY_PRICES_SET);
    CHECK_EQ_U64(test, selector->folds[3].kind, TRADE_FOREIGN_INVOICES_LINES_SET);
}

static void t_suppliers_are_added_renamed_and_capped_at_four(ctest_t *test) {
    supply_keep_kit_reset();
    kit_supplier(first_eik, "First Ltd");
    kit_supplier(first_eik, "First Trading Ltd");
    kit_supplier("175000002", "Second");
    kit_supplier("175000003", "Third");
    kit_supplier("1750000040001", "Fourth");
    kit_supplier("175000005", "Fifth");
    kit_supplier("", "Nobody");
    CHECK_EQ_U64(test, kit_book()->supplier_count, 4);
    CHECK_EQ_STR(test, kit_book()->suppliers[0].name, "First Trading Ltd");
    CHECK_EQ_U64(test, kit_book()->refused, 2);
}

static void t_articles_are_kept_per_supplier(ctest_t *test) {
    kit_article wrong = crate;
    supply_keep_kit_reset();
    kit_article_set(&bottle);
    CHECK_EQ_U64(test, kit_book()->refused, 1);
    kit_supplier(first_eik, "First");
    kit_article_set(&bottle);
    kit_article_set(&crate);
    wrong.unit = 3;
    kit_article_set(&wrong);
    wrong = crate;
    wrong.pack_milli = 0;
    kit_article_set(&wrong);
    wrong.code = "";
    wrong.pack_milli = 1000;
    kit_article_set(&wrong);
    CHECK_EQ_U64(test, kit_book()->suppliers[0].article_count, 2);
    CHECK_EQ_U64(test, kit_book()->refused, 4);
    CHECK_EQ_I64(test, kit_find(first_eik, "C-24")->pack_milli, 24000);
    CHECK_EQ_U64(test, kit_find(first_eik, "B-07")->stock, 7);
    CHECK(test, kit_find(first_eik, "X") == NULL);
}

static void t_prices_are_kept_newest_first(ctest_t *test) {
    kit_row row = {.code = "B-07", .cents = 1500, .vat_permille = 200};
    supply_keep_kit_reset();
    kit_supplier(first_eik, "First");
    kit_article_set(&bottle);
    kit_prices(first_eik, DAY, &row, 1);
    row.cents = 1400;
    kit_prices(first_eik, DAY - 30, &row, 1);
    row.cents = 1600;
    kit_prices(first_eik, DAY + 30, &row, 1);
    row.cents = 1550;
    kit_prices(first_eik, DAY, &row, 1);
    CHECK_EQ_U64(test, kit_find(first_eik, "B-07")->price_count, 3);
    CHECK_EQ_I64(test, supply_book_price_on(kit_find(first_eik, "B-07"), DAY)->net_pack_cents, 1550);
    CHECK_EQ_I64(test, supply_book_price_on(kit_find(first_eik, "B-07"), DAY - 1)->net_pack_cents, 1400);
    CHECK(test, supply_book_price_on(kit_find(first_eik, "B-07"), DAY - 31) == NULL);
    CHECK_EQ_I64(test, latest_cents("B-07"), 1600);
}

static void t_eight_prices_are_kept_and_older_ones_leave(ctest_t *test) {
    kit_row row = {.code = "B-07", .cents = 100, .vat_permille = 200};
    supply_keep_kit_reset();
    kit_supplier(first_eik, "First");
    kit_article_set(&bottle);
    for (int32_t step = 0; step < 9; step++) {
        row.cents = 100 + step;
        kit_prices(first_eik, DAY + step, &row, 1);
    }
    CHECK_EQ_U64(test, kit_find(first_eik, "B-07")->price_count, 8);
    CHECK(test, supply_book_price_on(kit_find(first_eik, "B-07"), DAY) == NULL);
    row.cents = 1;
    kit_prices(first_eik, DAY - 5, &row, 1);
    CHECK_EQ_I64(test, kit_find(first_eik, "B-07")->prices[7].effective, DAY + 1);
    CHECK_EQ_I64(test, latest_cents("B-07"), 108);
}

static void t_unknown_codes_and_broken_lists_are_counted(ctest_t *test) {
    kit_row rows[2] = {{.code = "B-07", .cents = 900, .vat_permille = 200}, {.code = "Z-99", .cents = 900, .vat_permille = 200}};
    supply_keep_kit_reset();
    kit_supplier(first_eik, "First");
    kit_article_set(&bottle);
    kit_prices(first_eik, DAY, rows, 2);
    kit_prices("175000009", DAY, rows, 2);
    kit_prices(first_eik, 1, rows, 2);
    CHECK_EQ_U64(test, kit_book()->unmatched, 1);
    CHECK_EQ_U64(test, kit_book()->refused, 2);
    CHECK_EQ_U64(test, kit_book()->observed, 1);
}

static void t_invoice_lines_become_pack_prices(ctest_t *test) {
    kit_line lines[5] = {{.code = "B-07", .quantity_milli = 6000, .cents = 1250, .unit = INVOICES_UNIT_PIECE},
                         {.code = "C-24", .quantity_milli = 2000, .cents = 115, .unit = INVOICES_UNIT_PIECE},
                         {.code = "C-24", .quantity_milli = 1000, .cents = 2600, .unit = INVOICES_UNIT_PACK},
                         {.code = "B-07", .quantity_milli = 1000, .cents = 2000, .unit = INVOICES_UNIT_LITRE},
                         {.code = "C-24", .quantity_milli = 1000, .cents = 500, .unit = INVOICES_UNIT_KILOGRAM}};
    supply_keep_kit_reset();
    kit_supplier(first_eik, "First");
    kit_article_set(&bottle);
    kit_article_set(&crate);
    supply_keep_kit_lines(first_eik, DAY, lines, 2);
    CHECK_EQ_I64(test, latest_cents("B-07"), 1250);
    CHECK_EQ_I64(test, latest_cents("C-24"), 2760);
    CHECK_EQ_U64(test, kit_find(first_eik, "C-24")->prices[0].source, SUPPLY_SOURCE_INVOICE);
    supply_keep_kit_lines(first_eik, DAY + 1, lines + 2, 3);
    CHECK_EQ_I64(test, latest_cents("C-24"), 2600);
    CHECK_EQ_I64(test, latest_cents("B-07"), 1400);
    CHECK_EQ_U64(test, kit_book()->unmatched, 1);
}

static void t_lines_that_say_no_price_are_skipped(ctest_t *test) {
    kit_line lines[3] = {{.code = "B-07", .quantity_milli = -1000, .cents = 1250, .unit = INVOICES_UNIT_PIECE},
                         {.code = "", .quantity_milli = 1000, .cents = 1250, .unit = INVOICES_UNIT_PIECE},
                         {.code = "B-07", .quantity_milli = 1000, .cents = 0, .unit = INVOICES_UNIT_PIECE}};
    supply_keep_kit_reset();
    kit_supplier(first_eik, "First");
    kit_article_set(&bottle);
    supply_keep_kit_lines(first_eik, DAY, lines, 3);
    supply_keep_kit_lines("175000009", DAY, lines, 3);
    supply_keep_kit_lines(first_eik, 0, lines, 3);
    CHECK_EQ_U64(test, kit_book()->unmatched, 3);
    CHECK_EQ_U64(test, kit_book()->observed, 0);
    CHECK_EQ_I64(test, latest_cents("B-07"), -1);
}

CTEST_SUITE("supply_keep", {"the_module_is_pinned", t_the_module_is_pinned},
            {"suppliers_are_added_renamed_and_capped_at_four", t_suppliers_are_added_renamed_and_capped_at_four},
            {"articles_are_kept_per_supplier", t_articles_are_kept_per_supplier},
            {"prices_are_kept_newest_first", t_prices_are_kept_newest_first},
            {"eight_prices_are_kept_and_older_ones_leave", t_eight_prices_are_kept_and_older_ones_leave},
            {"unknown_codes_and_broken_lists_are_counted", t_unknown_codes_and_broken_lists_are_counted},
            {"invoice_lines_become_pack_prices", t_invoice_lines_become_pack_prices},
            {"lines_that_say_no_price_are_skipped", t_lines_that_say_no_price_are_skipped})
