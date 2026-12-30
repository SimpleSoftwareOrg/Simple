#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/view_match/tests/view_match_bench.h"

enum { FULL_REPLY_BYTES = 8192, FULL_INVOICES = 31, FULL_INVOICE_CENTS = 100, FULL_LINE_CENTS = -3100 };

static const char full_iban[] = "BG00EXMP00000000000000";
static const char full_tail[] = "00014000 81e00000\n";
static const char full_cash_tail[] = "00018000 81e00000\n";

static bool full_line(int64_t cents) {
    vm_account_seed main_account = {.label = "main", .kind = BOOKS_ACCOUNT_BANK, .currency = VM_EUR, .opened = "2026-01-01"};
    vm_statement_seed statement = {.account = 1, .from = "2026-11-01", .until = "2026-11-30", .n_lines = 1};
    vm_line_seed line = {.statement = 1, .booked = "2026-11-18", .amount_cents = cents, .seq = 1, .kind = 1,
                         .name = "Sample Supplier", .reference = "ref 7", .party_account = full_iban};
    return vm_open() && vm_account(&main_account) == 1 && vm_statement(&statement) == 1 && vm_line(&line) == 1;
}

static bool full_cash(int32_t cents) {
    vm_entry_seed entry = {.night = "2026-11-20", .direction = LEDGER_SHARED_OUT, .amount_cents = cents,
                           .category = LEDGER_SHARED_CATEGORY_SUPPLIES};
    return vm_open() && vm_entry(&entry) == 1;
}

static void full_request(int32_t cents) {
    money_bank_request *request = &vm_bank()->request[0];
    memset(request, 0, sizeof *request);
    request->request = 1;
    request->amount_cents = cents;
    request->status = MONEY_BANK_REQUESTED;
    vm_bank()->n_requests = 1;
}

static void full_invoices(uint32_t count, uint8_t paid_by) {
    for (uint32_t index = 0; index < count; index++) {
        money_invoices_record *record = &vm_invoices()->records[index];
        memset(record, 0, sizeof *record);
        record->gross_cents = FULL_INVOICE_CENTS;
        record->currency = VM_EUR;
        record->verdict = MONEY_INVOICES_VERDICT_INVOICE;
        record->paid_by = paid_by;
        record->paid_ref = 1;
    }
    vm_invoices()->n_records = count;
}

static const char *full_says(const books_answered *answered, const char *tail, uint32_t tail_bytes) {
    static char kept[FULL_REPLY_BYTES];
    bool is_error = true;
    core_str_t text;
    if (vm_deliver(answered, tail, tail_bytes, false) != EVTEST_OK) return "(not delivered)";
    if (!vm_rendered(&text, &is_error) || is_error || text.len >= sizeof kept) return "(no reply)";
    memcpy(kept, text.ptr, text.len);
    kept[text.len] = 0;
    return kept;
}

static void t_a_match_of_33_items_says_that_it_is_too_large(ctest_t *test) {
    books_answered answered = vm_answered(VIEW_MATCH_TOOL_APPLY, BOOKS_OUTCOME_DONE);
    const char *text;
    CHECK(test, full_line(FULL_LINE_CENTS));
    full_request(-FULL_LINE_CENTS);
    full_invoices(FULL_INVOICES, INVOICES_PAID_BY_REQUEST);
    answered.month_day = vm_day("2026-11-01");
    answered.count = 1;
    answered.item = 1;
    text = full_says(&answered, full_tail, sizeof full_tail - 1u);
    CHECK(test, strstr(text, ": 0 matches made, 1 not made.\nNot made: line 1 ") != NULL);
    CHECK(test, strstr(text, ", invoice 31, request 1: it needs more than the 32 items that one match can hold.\n") != NULL);
    CHECK(test, strstr(text, "could not be recorded") == NULL);
}

static void t_a_request_with_32_invoices_names_the_missing_one(ctest_t *test) {
    books_answered answered = vm_answered(VIEW_MATCH_TOOL_APPLY, BOOKS_OUTCOME_DONE);
    const char *text;
    CHECK(test, full_line(FULL_LINE_CENTS - FULL_INVOICE_CENTS));
    full_request(-FULL_LINE_CENTS + FULL_INVOICE_CENTS);
    full_invoices(FULL_INVOICES + 1u, INVOICES_PAID_BY_REQUEST);
    answered.month_day = vm_day("2026-11-01");
    answered.count = 1;
    answered.item = 1;
    text = full_says(&answered, full_tail, sizeof full_tail - 1u);
    CHECK(test, strstr(text, ": 0 matches made, 1 not made.\nNot made: line 1 ") != NULL);
    CHECK(test, strstr(text, ", invoice 31, request 1, 1 more invoice: it needs more than the 32 items that one match can hold.\n") != NULL);
    CHECK(test, strstr(text, "could not be recorded") == NULL);
}

static void t_a_cash_entry_with_32_invoices_says_that_it_is_too_large(ctest_t *test) {
    books_answered answered = vm_answered(VIEW_MATCH_TOOL_APPLY, BOOKS_OUTCOME_DONE);
    const char *text;
    CHECK(test, full_cash((int32_t)(FULL_INVOICES + 1u) * FULL_INVOICE_CENTS));
    full_invoices(FULL_INVOICES + 1u, INVOICES_PAID_BY_LEDGER);
    answered.month_day = vm_day("2026-11-01");
    answered.count = 1;
    answered.item = 1;
    text = full_says(&answered, full_cash_tail, sizeof full_cash_tail - 1u);
    CHECK(test, strstr(text, ": 0 matches made, 1 not made.\nNot made: cash 1 -32.00 EUR, ") != NULL);
    CHECK(test, strstr(text, ", invoice 31, 1 more invoice: it needs more than the 32 items that one match can hold.\n") != NULL);
    CHECK(test, strstr(text, "could not be recorded") == NULL);
}

static void t_a_cash_entry_with_33_invoices_names_both_missing(ctest_t *test) {
    books_answered answered = vm_answered(VIEW_MATCH_TOOL_APPLY, BOOKS_OUTCOME_DONE);
    const char *text;
    CHECK(test, full_cash((int32_t)(FULL_INVOICES + 2u) * FULL_INVOICE_CENTS));
    full_invoices(FULL_INVOICES + 2u, INVOICES_PAID_BY_LEDGER);
    answered.month_day = vm_day("2026-11-01");
    answered.count = 1;
    answered.item = 1;
    text = full_says(&answered, full_cash_tail, sizeof full_cash_tail - 1u);
    CHECK(test, strstr(text, ": 0 matches made, 1 not made.\nNot made: cash 1 -33.00 EUR, ") != NULL);
    CHECK(test, strstr(text, ", invoice 31, 2 more invoices: it needs more than the 32 items that one match can hold.\n") != NULL);
    CHECK(test, strstr(text, "could not be recorded") == NULL);
}

static void t_a_cash_entry_with_31_invoices_is_unchanged(ctest_t *test) {
    books_answered answered = vm_answered(VIEW_MATCH_TOOL_APPLY, BOOKS_OUTCOME_DONE);
    const char *text;
    CHECK(test, full_cash((int32_t)FULL_INVOICES * FULL_INVOICE_CENTS));
    full_invoices(FULL_INVOICES, INVOICES_PAID_BY_LEDGER);
    answered.month_day = vm_day("2026-11-01");
    answered.count = 1;
    answered.item = 1;
    text = full_says(&answered, full_cash_tail, sizeof full_cash_tail - 1u);
    CHECK(test, strstr(text, ": 0 matches made, 1 not made.\nNot made: cash 1 -31.00 EUR, ") != NULL);
    CHECK(test, strstr(text, ", invoice 31: the change could not be recorded.\n") != NULL);
    CHECK(test, strstr(text, "more invoice") == NULL);
}

CTEST_SUITE("view_match_full",
            {"a_match_of_33_items_says_that_it_is_too_large", t_a_match_of_33_items_says_that_it_is_too_large},
            {"a_request_with_32_invoices_names_the_missing_one", t_a_request_with_32_invoices_names_the_missing_one},
            {"a_cash_entry_with_32_invoices_says_that_it_is_too_large",
             t_a_cash_entry_with_32_invoices_says_that_it_is_too_large},
            {"a_cash_entry_with_33_invoices_names_both_missing", t_a_cash_entry_with_33_invoices_names_both_missing},
            {"a_cash_entry_with_31_invoices_is_unchanged", t_a_cash_entry_with_31_invoices_is_unchanged})
