#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/money/books/planner/tests/planner_world.h"

enum { FULL_INVOICES = 31, FULL_INVOICE_CENTS = 100 };

static const char full_iban[] = "BG00EXMP00000000000000";

static bool full_request(uint32_t invoices) {
    int32_t cents = (int32_t)invoices * FULL_INVOICE_CENTS;
    if (scene_line(1, "2026-11-18", -cents, SCENE_KIND_TRANSFER_OUT) != 1) return false;
    if (!scene_line_texts(1, "Sample Supplier", "ref 7", full_iban)) return false;
    if (scene_request(cents, full_iban, "2026-11-10") != 1) return false;
    for (uint32_t made = 1; made <= invoices; made++) {
        if (scene_invoice(FULL_INVOICE_CENTS, INVOICES_KIND_INVOICE, NULL, NULL) != made) return false;
        if (!scene_link(made, INVOICES_PAID_BY_REQUEST, 1)) return false;
    }
    return true;
}

static void t_a_request_with_31_invoices_is_not_matched(ctest_t *test) {
    const books_answered *answered;
    uint32_t word = 0;
    CHECK(test, scene_open() && scene_match_world());
    CHECK(test, full_request(FULL_INVOICES));
    answered = direct_apply("2026-11-01", 0);
    CHECK(test, direct_sound());
    CHECK_EQ_I64(test, answered->count, 1);
    CHECK_EQ_U64(test, direct_applied(0, &word).failure, PLANNER_FAIL_NOT_RECORDED);
    CHECK_EQ_U64(test, word, (uint32_t)PLANNER_CODE_REQUEST << 14u);
    CHECK_EQ_U64(test, direct_total(), 1);
}

static void t_a_request_with_30_invoices_is_matched(ctest_t *test) {
    uint32_t word = 0;
    CHECK(test, scene_open() && scene_match_world());
    CHECK(test, full_request(FULL_INVOICES - 1u));
    CHECK_EQ_I64(test, direct_apply("2026-11-01", 0)->count, 1);
    CHECK(test, direct_sound());
    CHECK_EQ_U64(test, direct_applied(0, &word).failure, PLANNER_FAIL_NONE);
    CHECK_EQ_U64(test, direct_count(BOOKS_RECON_MEMBER_ADDED), RECON_MATCH_MEMBERS_MAX);
}

static bool full_cash(uint32_t invoices) {
    int32_t cents = (int32_t)invoices * FULL_INVOICE_CENTS;
    if (scene_cash("2026-11-20", -cents, LEDGER_SHARED_KIND_EXPENSE, LEDGER_SHARED_CATEGORY_SUPPLIES) != 1) return false;
    for (uint32_t made = 1; made <= invoices; made++) {
        if (scene_invoice(FULL_INVOICE_CENTS, INVOICES_KIND_INVOICE, NULL, NULL) != made) return false;
        if (!scene_link(made, INVOICES_PAID_BY_LEDGER, 1)) return false;
    }
    return true;
}

static bool full_linked_plan_fits(rules_plan *plan) {
    rules_inputs reads = {.book = scene_book(), .matches = scene_matches(), .ledger = scene_ledger(),
                          .invoices = scene_invoices(), .bank = scene_bank(), .draft = NULL};
    rules_item item;
    if (!planner_item_of(scene_book(), (uint32_t)PLANNER_CODE_LINKED << 14u, &item)) return false;
    return rules_plan_of(&reads, &item, &item.candidates[0], plan);
}

static void t_a_cash_entry_with_31_invoices_is_matched(ctest_t *test) {
    uint32_t word = 0;
    CHECK(test, scene_open() && scene_match_world());
    CHECK(test, full_cash(FULL_INVOICES));
    CHECK_EQ_I64(test, direct_apply("2026-11-01", 0)->count, 1);
    CHECK(test, direct_sound());
    CHECK_EQ_U64(test, direct_applied(0, &word).failure, PLANNER_FAIL_NONE);
    CHECK_EQ_U64(test, direct_count(BOOKS_RECON_MEMBER_ADDED), RECON_MATCH_MEMBERS_MAX);
}

static void t_a_cash_entry_with_32_invoices_is_not_matched(ctest_t *test) {
    static rules_plan plan;
    const books_answered *answered;
    CHECK(test, scene_open() && scene_match_world());
    CHECK(test, full_cash(FULL_INVOICES + 1u));
    answered = direct_apply("2026-11-01", 0);
    CHECK(test, direct_sound());
    CHECK_EQ_I64(test, answered->count, 0);
    CHECK_EQ_U64(test, direct_count(BOOKS_RECON_MEMBER_ADDED), 0);
    CHECK_EQ_U64(test, direct_total(), 1);
    CHECK(test, !full_linked_plan_fits(&plan));
}

static void t_a_cash_entry_with_33_invoices_is_not_matched(ctest_t *test) {
    static rules_plan plan;
    const books_answered *answered;
    CHECK(test, scene_open() && scene_match_world());
    CHECK(test, full_cash(FULL_INVOICES + 2u));
    answered = direct_apply("2026-11-01", 0);
    CHECK(test, direct_sound());
    CHECK_EQ_I64(test, answered->count, 0);
    CHECK_EQ_U64(test, direct_count(BOOKS_RECON_MEMBER_ADDED), 0);
    CHECK_EQ_U64(test, direct_total(), 1);
    CHECK(test, !full_linked_plan_fits(&plan));
}

CTEST_SUITE("planner_full", {"a_request_with_31_invoices_is_not_matched", t_a_request_with_31_invoices_is_not_matched},
            {"a_request_with_30_invoices_is_matched", t_a_request_with_30_invoices_is_matched},
            {"a_cash_entry_with_31_invoices_is_matched", t_a_cash_entry_with_31_invoices_is_matched},
            {"a_cash_entry_with_32_invoices_is_not_matched", t_a_cash_entry_with_32_invoices_is_not_matched},
            {"a_cash_entry_with_33_invoices_is_not_matched", t_a_cash_entry_with_33_invoices_is_not_matched})
