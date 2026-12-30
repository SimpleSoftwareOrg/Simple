#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/monthcheck/tests/monthcheck_world.h"

static monthcheck_list list;
static books_month_figures figures;

static const monthcheck_item *item(uint8_t kind) {
    return &list.items[kind - 1u];
}

static bool check_on(const char *today) {
    return world_check("2026-11-01", today, &list);
}

static bool mark(uint8_t item_kind, uint8_t action, int64_t decided_s) {
    return world_mark(&(world_mark_spec){.month = "2026-11-01", .item = item_kind, .action = action,
                                         .decided_s = decided_s});
}

static bool waived_and_ready(uint8_t kind) {
    return mark(kind, BOOKS_MARK_WAIVE, world_utc("2026-12-09", WORLD_NOON)) && check_on("2026-12-09") &&
           item(kind)->state == MONTHCHECK_WAIVED && list.ready != 0;
}

static void t_a_waiver_closes_the_invoices_and_the_matching(ctest_t *test) {
    CHECK(test, world_clean_month());
    CHECK(test, monthcheck_world_invoice(&(world_invoice_spec){.state = INVOICES_NEW, .seen_day = "2026-11-20"}) != 0);
    CHECK(test, check_on("2026-12-09"));
    CHECK_EQ_U64(test, item(BOOKS_ITEM_INVOICES)->state, MONTHCHECK_OPEN);
    CHECK_EQ_U64(test, list.ready, 0);
    CHECK(test, waived_and_ready(BOOKS_ITEM_INVOICES));
    CHECK(test, world_clean_month());
    CHECK(test, world_match(BOOKS_MEMBER_CASH, 2, 10000, "2026-11-14") != 0);
    CHECK(test, check_on("2026-12-09"));
    CHECK_EQ_U64(test, item(BOOKS_ITEM_BANK_MATCHED)->state, MONTHCHECK_OPEN);
    CHECK_EQ_U64(test, list.ready, 0);
    CHECK(test, waived_and_ready(BOOKS_ITEM_BANK_MATCHED));
}

static bool dissolve(uint32_t match) {
    books_recon_dissolved dissolved;
    memset(&dissolved, 0, sizeof dissolved);
    dissolved.match = match;
    dissolved.person = WORLD_PERSON;
    return world_fold(WORLD_TO_RECON, BOOKS_RECON_DISSOLVED, &dissolved, sizeof dissolved);
}

static void t_a_dissolved_match_is_not_the_unbalanced_one(ctest_t *test) {
    uint32_t dissolved;
    uint32_t live;
    CHECK(test, world_clean_month());
    dissolved = world_match(BOOKS_MEMBER_CASH, 2, 10000, "2026-11-14");
    CHECK(test, dissolve(dissolved));
    live = world_match(BOOKS_MEMBER_CASH, 2, 10000, "2026-11-14");
    CHECK(test, dissolved != 0 && live > dissolved);
    CHECK(test, check_on("2026-12-09"));
    CHECK_EQ_U64(test, item(BOOKS_ITEM_BANK_MATCHED)->code, MONTHCHECK_CODE_MATCH_UNBALANCED);
    CHECK_EQ_U64(test, item(BOOKS_ITEM_BANK_MATCHED)->count, 1);
    CHECK_EQ_U64(test, item(BOOKS_ITEM_BANK_MATCHED)->subject, live);
}

static void t_a_count_after_the_last_night_is_named_by_no_entry(ctest_t *test) {
    world_reset();
    CHECK(test, world_account("2026-10-01", NULL) == 1);
    CHECK(test, check_on("2026-12-09"));
    CHECK_EQ_U64(test, item(BOOKS_ITEM_CASH)->code, MONTHCHECK_CODE_NO_COUNT);
    CHECK_EQ_U64(test, item(BOOKS_ITEM_CASH)->subject, 0);
}

static bool void_entry(uint32_t entry) {
    money_ledger_entry_voided voided;
    memset(&voided, 0, sizeof voided);
    voided.entry = entry;
    voided.voided_by = WORLD_PERSON;
    voided.number = 1;
    return world_fold(WORLD_TO_LEDGER, MONEY_LEDGER_ENTRY_VOIDED, &voided, sizeof voided);
}

static void t_a_voided_cash_entry_leaves_the_figures_and_the_checklist(ctest_t *test) {
    uint32_t entry;
    CHECK(test, world_clean_month());
    entry = monthcheck_world_cash("2026-11-20", LEDGER_SHARED_OUT, 1500);
    CHECK(test, world_figures("2026-11-01", &figures));
    CHECK_EQ_I64(test, figures.cash_net_cents, 7500 - 1500);
    CHECK(test, void_entry(entry));
    CHECK(test, world_figures("2026-11-01", &figures) && check_on("2026-12-09"));
    CHECK_EQ_I64(test, figures.cash_net_cents, 7500);
    CHECK_EQ_U64(test, item(BOOKS_ITEM_CASH)->state, MONTHCHECK_DONE);
}

static void t_a_provisional_cash_entry_counts_in_the_figures(ctest_t *test) {
    uint32_t entry;
    CHECK(test, world_clean_month());
    entry = monthcheck_world_cash("2026-11-20", LEDGER_SHARED_IN, 1500);
    CHECK(test, entry != 0);
    world_now()->ledger.ledger.entries[entry - 1u].flags |= LEDGER_SHARED_FLAG_PROVISIONAL;
    CHECK(test, world_figures("2026-11-01", &figures));
    CHECK_EQ_I64(test, figures.cash_net_cents, 7500 + 1500);
}

static bool void_line(uint32_t line) {
    books_bankbook_voided voided;
    memset(&voided, 0, sizeof voided);
    voided.target = line;
    voided.what = BOOKS_VOID_LINE;
    voided.reason = BOOKS_VOID_DUPLICATE;
    voided.person = WORLD_PERSON;
    return world_fold(WORLD_TO_BANK, BOOKS_BANKBOOK_VOIDED, &voided, sizeof voided) &&
           bankbook_line_of(&world_now()->bankbook.book, line)->void_reason != 0;
}

static void t_a_voided_bank_line_leaves_the_figures_and_the_matching(ctest_t *test) {
    uint32_t line;
    CHECK(test, world_clean_month());
    line = monthcheck_world_line(1, 1, "2026-11-25", -3000);
    CHECK(test, world_figures("2026-11-01", &figures));
    CHECK_EQ_I64(test, figures.bank_net_cents, -7000 - 3000);
    CHECK(test, void_line(line));
    CHECK(test, world_figures("2026-11-01", &figures) && check_on("2026-12-09"));
    CHECK_EQ_I64(test, figures.bank_net_cents, -7000);
    CHECK_EQ_U64(test, item(BOOKS_ITEM_BANK_MATCHED)->state, MONTHCHECK_DONE);
}

static void t_a_later_account_alone_in_use_is_enough(ctest_t *test) {
    world_reset();
    CHECK(test, world_account("2026-09-01", "2026-10-31") == 1 && world_account("2026-11-01", NULL) == 2);
    CHECK(test, check_on("2026-12-09"));
    CHECK_EQ_U64(test, item(BOOKS_ITEM_STATEMENTS)->code, MONTHCHECK_CODE_STATEMENT_GAP);
    CHECK_EQ_U64(test, item(BOOKS_ITEM_STATEMENTS)->subject, 2);
    CHECK_EQ_U64(test, item(BOOKS_ITEM_BANK_MATCHED)->state, MONTHCHECK_DONE);
}

static void t_the_package_must_be_confirmed_after_the_second_of_the_close(ctest_t *test) {
    int64_t closed_s = world_utc("2026-12-09", WORLD_NOON);
    CHECK(test, world_clean_month() && world_close("2026-11-01", closed_s));
    CHECK(test, mark(BOOKS_ITEM_PACKAGE_SENT, BOOKS_MARK_CONFIRM, closed_s));
    CHECK(test, check_on("2026-12-11"));
    CHECK_EQ_U64(test, item(BOOKS_ITEM_PACKAGE_SENT)->state, MONTHCHECK_OPEN);
    CHECK(test, mark(BOOKS_ITEM_PACKAGE_SENT, BOOKS_MARK_WITHDRAW, closed_s));
    CHECK(test, mark(BOOKS_ITEM_PACKAGE_SENT, BOOKS_MARK_CONFIRM, closed_s + 1));
    CHECK(test, check_on("2026-12-11"));
    CHECK_EQ_U64(test, item(BOOKS_ITEM_PACKAGE_SENT)->state, MONTHCHECK_DONE);
}

static void t_a_month_without_the_review_is_not_ready(ctest_t *test) {
    CHECK(test, world_clean_month());
    CHECK(test, mark(BOOKS_ITEM_UNDOCUMENTED_REVIEWED, BOOKS_MARK_WITHDRAW, world_utc("2026-12-05", WORLD_NOON)));
    CHECK(test, check_on("2026-12-09"));
    CHECK_EQ_U64(test, item(BOOKS_ITEM_UNDOCUMENTED_REVIEWED)->code, MONTHCHECK_CODE_NOT_CONFIRMED);
    CHECK_EQ_U64(test, item(BOOKS_ITEM_UNDOCUMENTED_REVIEWED)->subject, 0);
    CHECK_EQ_U64(test, list.ready, 0);
}

static void t_an_item_whose_facts_are_missing_says_nothing_but_unknown(ctest_t *test) {
    monthcheck_inputs inputs;
    CHECK(test, world_clean_month());
    inputs = monthcheck_world_inputs();
    inputs.invoices = NULL;
    memset(&list, 0xFF, sizeof list);
    CHECK(test, monthcheck_check(&inputs, world_day("2026-11-01"), world_day("2026-12-09"), &list));
    CHECK_EQ_U64(test, item(BOOKS_ITEM_INVOICES)->state, MONTHCHECK_UNKNOWN);
    CHECK_EQ_U64(test, item(BOOKS_ITEM_INVOICES)->code, MONTHCHECK_CODE_NONE);
    CHECK_EQ_U64(test, item(BOOKS_ITEM_INVOICES)->count, 0);
    CHECK_EQ_I64(test, item(BOOKS_ITEM_INVOICES)->target_day, world_day("2026-12-05"));
    CHECK_EQ_U64(test, item(BOOKS_ITEM_CASH)->state, MONTHCHECK_DONE);
    CHECK_EQ_U64(test, list.ready, 0);
}

CTEST_SUITE("monthcheck_gaps",
            {"a_waiver_closes_the_invoices_and_the_matching", t_a_waiver_closes_the_invoices_and_the_matching},
            {"a_dissolved_match_is_not_the_unbalanced_one", t_a_dissolved_match_is_not_the_unbalanced_one},
            {"a_count_after_the_last_night_is_named_by_no_entry",
             t_a_count_after_the_last_night_is_named_by_no_entry},
            {"a_voided_cash_entry_leaves_the_figures_and_the_checklist",
             t_a_voided_cash_entry_leaves_the_figures_and_the_checklist},
            {"a_provisional_cash_entry_counts_in_the_figures", t_a_provisional_cash_entry_counts_in_the_figures},
            {"a_voided_bank_line_leaves_the_figures_and_the_matching",
             t_a_voided_bank_line_leaves_the_figures_and_the_matching},
            {"a_later_account_alone_in_use_is_enough", t_a_later_account_alone_in_use_is_enough},
            {"the_package_must_be_confirmed_after_the_second_of_the_close",
             t_the_package_must_be_confirmed_after_the_second_of_the_close},
            {"a_month_without_the_review_is_not_ready", t_a_month_without_the_review_is_not_ready},
            {"an_item_whose_facts_are_missing_says_nothing_but_unknown",
             t_an_item_whose_facts_are_missing_says_nothing_but_unknown})
