#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/sim/testfit/testfit.h"
#include "systems/money/books/view_match/tests/view_match_bench.h"
#include "systems/money/books/view_match/tests/view_match_model.h"

enum {
    FULL_REPLY_BYTES = 8192,
    FULL_INVOICE_CENTS = 100,
    FULL_REQUEST_AT_LIMIT = 30,
    FULL_REQUEST_ONE_OVER = 31,
    FULL_REQUEST_TWO_OVER = 32,
    FULL_LINKED_AT_LIMIT = 31,
    FULL_LINKED_ONE_OVER = 32,
    FULL_LINKED_TWO_OVER = 33
};

static const char full_iban[] = "BG00EXMP00000000000000";
static const char full_request_tail[] = "00014000 81e00000\n";
static const char full_linked_tail[] = "00018000 81e00000\n";

static const char full_expect_32[] =
    "Applied certain suggestions for 2026-11: 0 matches made, 1 not made.\n"
    "Not made: line 1 -30.00 EUR, invoice 1, invoice 2, invoice 3, invoice 4, invoice 5, invoice 6, invoice 7, invoice 8, invoice 9, invoice 10, "
    "invoice 11, invoice 12, invoice 13, invoice 14, invoice 15, invoice 16, invoice 17, invoice 18, invoice 19, invoice 20, invoice 21, invoice 22, "
    "invoice 23, invoice 24, invoice 25, invoice 26, invoice 27, invoice 28, invoice 29, invoice 30, request 1: the change could not be recorded.\n"
    "Still unmatched in 2026-11: 1 bank line, 30.00 EUR; 0 cash entries, 0.00 EUR.\n";

static const char full_expect_33[] =
    "Applied certain suggestions for 2026-11: 0 matches made, 1 not made.\n"
    "Not made: line 1 -31.00 EUR, invoice 1, invoice 2, invoice 3, invoice 4, invoice 5, invoice 6, invoice 7, invoice 8, invoice 9, invoice 10, "
    "invoice 11, invoice 12, invoice 13, invoice 14, invoice 15, invoice 16, invoice 17, invoice 18, invoice 19, invoice 20, invoice 21, invoice 22, "
    "invoice 23, invoice 24, invoice 25, invoice 26, invoice 27, invoice 28, invoice 29, invoice 30, invoice 31, request 1: "
    "it needs more than the 32 items that one match can hold.\n"
    "Still unmatched in 2026-11: 1 bank line, 31.00 EUR; 0 cash entries, 0.00 EUR.\n";

static const char full_expect_34[] =
    "Applied certain suggestions for 2026-11: 0 matches made, 1 not made.\n"
    "Not made: line 1 -32.00 EUR, invoice 1, invoice 2, invoice 3, invoice 4, invoice 5, invoice 6, invoice 7, invoice 8, invoice 9, invoice 10, "
    "invoice 11, invoice 12, invoice 13, invoice 14, invoice 15, invoice 16, invoice 17, invoice 18, invoice 19, invoice 20, invoice 21, invoice 22, "
    "invoice 23, invoice 24, invoice 25, invoice 26, invoice 27, invoice 28, invoice 29, invoice 30, invoice 31, request 1, 1 more invoice: "
    "it needs more than the 32 items that one match can hold.\n"
    "Still unmatched in 2026-11: 1 bank line, 32.00 EUR; 0 cash entries, 0.00 EUR.\n";

static const char full_expect_linked_32[] =
    "Applied certain suggestions for 2026-11: 0 matches made, 1 not made.\n"
    "Not made: cash 1 -31.00 EUR, invoice 1, invoice 2, invoice 3, invoice 4, invoice 5, invoice 6, invoice 7, invoice 8, invoice 9, invoice 10, "
    "invoice 11, invoice 12, invoice 13, invoice 14, invoice 15, invoice 16, invoice 17, invoice 18, invoice 19, invoice 20, invoice 21, invoice 22, "
    "invoice 23, invoice 24, invoice 25, invoice 26, invoice 27, invoice 28, invoice 29, invoice 30, invoice 31: the change could not be recorded.\n"
    "Still unmatched in 2026-11: 0 bank lines, 0.00 EUR; 1 cash entry, 31.00 EUR.\n";

static const char full_expect_linked_33[] =
    "Applied certain suggestions for 2026-11: 0 matches made, 1 not made.\n"
    "Not made: cash 1 -32.00 EUR, invoice 1, invoice 2, invoice 3, invoice 4, invoice 5, invoice 6, invoice 7, invoice 8, invoice 9, invoice 10, "
    "invoice 11, invoice 12, invoice 13, invoice 14, invoice 15, invoice 16, invoice 17, invoice 18, invoice 19, invoice 20, invoice 21, invoice 22, "
    "invoice 23, invoice 24, invoice 25, invoice 26, invoice 27, invoice 28, invoice 29, invoice 30, invoice 31, 1 more invoice: "
    "it needs more than the 32 items that one match can hold.\n"
    "Still unmatched in 2026-11: 0 bank lines, 0.00 EUR; 1 cash entry, 32.00 EUR.\n";

static const char full_expect_linked_34[] =
    "Applied certain suggestions for 2026-11: 0 matches made, 1 not made.\n"
    "Not made: cash 1 -33.00 EUR, invoice 1, invoice 2, invoice 3, invoice 4, invoice 5, invoice 6, invoice 7, invoice 8, invoice 9, invoice 10, "
    "invoice 11, invoice 12, invoice 13, invoice 14, invoice 15, invoice 16, invoice 17, invoice 18, invoice 19, invoice 20, invoice 21, invoice 22, "
    "invoice 23, invoice 24, invoice 25, invoice 26, invoice 27, invoice 28, invoice 29, invoice 30, invoice 31, 2 more invoices: "
    "it needs more than the 32 items that one match can hold.\n"
    "Still unmatched in 2026-11: 0 bank lines, 0.00 EUR; 1 cash entry, 33.00 EUR.\n";

static bool full_line(int64_t cents) {
    vm_account_seed main_account = {.label = "main", .kind = BOOKS_ACCOUNT_BANK, .currency = VM_EUR, .opened = "2026-01-01"};
    vm_statement_seed statement = {.account = 1, .from = "2026-11-01", .until = "2026-11-30", .n_lines = 1};
    vm_line_seed line = {.statement = 1, .booked = "2026-11-18", .amount_cents = cents, .seq = 1, .kind = 1,
                         .name = "Sample Supplier", .reference = "ref 7", .party_account = full_iban};
    return vm_open() && vm_account(&main_account) == 1 && vm_statement(&statement) == 1 && vm_line(&line) == 1;
}

static void full_request(int32_t cents) {
    money_bank_request *request = &vm_bank()->request[0];
    memset(request, 0, sizeof *request);
    request->request = 1;
    request->amount_cents = cents;
    request->status = MONEY_BANK_REQUESTED;
    vm_bank()->n_requests = 1;
}

static void full_invoices_for(uint32_t count, uint8_t paid_by) {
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

static bool full_setup_request(uint32_t invoice_count) {
    int32_t cents = testfit_i32(invoice_count) * FULL_INVOICE_CENTS;
    if (!full_line(-cents)) return false;
    full_request(cents);
    full_invoices_for(invoice_count, INVOICES_PAID_BY_REQUEST);
    return true;
}

static bool full_setup_linked(uint32_t invoice_count) {
    vm_entry_seed seed = {.night = "2026-11-18", .direction = LEDGER_SHARED_OUT,
                          .amount_cents = testfit_i32(invoice_count) * FULL_INVOICE_CENTS,
                          .category = LEDGER_SHARED_CATEGORY_SUPPLIES};
    if (!vm_open() || vm_entry(&seed) != 1u) return false;
    full_invoices_for(invoice_count, INVOICES_PAID_BY_LEDGER);
    return true;
}

static bool full_text_same(core_str_t text, bool is_error, const model_reply *expected) {
    return !expected->silent && expected->is_error == is_error && expected->text.len == text.len &&
           memcmp(expected->text.ptr, text.ptr, text.len) == 0;
}

static bool full_model_agrees(const books_answered *answered, const char *tail, core_str_t text, bool is_error) {
    model_state state = {.book = vm_book(), .matches = vm_matches(), .ledger = vm_ledger(), .invoices = vm_invoices(),
                         .bank = vm_bank(), .venue = vm_venue(), .complete = true};
    model_call call = {.answered = answered, .tail = (const unsigned char *)tail, .tail_bytes = answered->text_bytes};
    model_reply expected = match_model_answered(&state, &call);
    return full_text_same(text, is_error, &expected);
}

static const char *full_says(const char *tail, bool *agrees) {
    static char kept[FULL_REPLY_BYTES];
    books_answered answered = vm_answered(VIEW_MATCH_TOOL_APPLY, BOOKS_OUTCOME_DONE);
    uint32_t tail_bytes = testfit_u32(strlen(tail));
    core_str_t text;
    bool is_error = true;
    answered.month_day = vm_day("2026-11-01");
    answered.count = 1;
    answered.item = 1;
    answered.text_bytes = testfit_u16(tail_bytes);
    *agrees = false;
    if (vm_deliver(&answered, tail, tail_bytes, false) != EVTEST_OK || !vm_rendered(&text, &is_error)) return "(no reply)";
    if (is_error || text.len >= sizeof kept) return "(bad reply)";
    memcpy(kept, text.ptr, text.len);
    kept[text.len] = 0;
    *agrees = full_model_agrees(&answered, tail, text, is_error);
    return kept;
}

static void t_a_match_of_32_items_fits_in_one_match(ctest_t *test) {
    bool agrees = false;
    CHECK(test, full_setup_request(FULL_REQUEST_AT_LIMIT));
    CHECK_EQ_STR(test, full_says(full_request_tail, &agrees), full_expect_32);
    CHECK(test, agrees);
}

static void t_a_match_of_33_items_says_that_it_is_too_large(ctest_t *test) {
    bool agrees = false;
    CHECK(test, full_setup_request(FULL_REQUEST_ONE_OVER));
    CHECK_EQ_STR(test, full_says(full_request_tail, &agrees), full_expect_33);
    CHECK(test, agrees);
}

static void t_a_match_of_34_items_says_that_it_is_too_large(ctest_t *test) {
    bool agrees = false;
    CHECK(test, full_setup_request(FULL_REQUEST_TWO_OVER));
    CHECK_EQ_STR(test, full_says(full_request_tail, &agrees), full_expect_34);
    CHECK(test, agrees);
}

static void t_a_linked_cash_match_of_32_items_fits(ctest_t *test) {
    bool agrees = false;
    CHECK(test, full_setup_linked(FULL_LINKED_AT_LIMIT));
    CHECK_EQ_STR(test, full_says(full_linked_tail, &agrees), full_expect_linked_32);
    CHECK(test, agrees);
}

static void t_a_linked_cash_match_of_33_items_names_the_one_missing(ctest_t *test) {
    bool agrees = false;
    CHECK(test, full_setup_linked(FULL_LINKED_ONE_OVER));
    CHECK_EQ_STR(test, full_says(full_linked_tail, &agrees), full_expect_linked_33);
    CHECK(test, agrees);
}

static void t_a_linked_cash_match_of_34_items_names_both_missing(ctest_t *test) {
    bool agrees = false;
    CHECK(test, full_setup_linked(FULL_LINKED_TWO_OVER));
    CHECK_EQ_STR(test, full_says(full_linked_tail, &agrees), full_expect_linked_34);
    CHECK(test, agrees);
}

CTEST_SUITE("view_match_full",
            {"a_match_of_32_items_fits_in_one_match", t_a_match_of_32_items_fits_in_one_match},
            {"a_match_of_33_items_says_that_it_is_too_large", t_a_match_of_33_items_says_that_it_is_too_large},
            {"a_match_of_34_items_says_that_it_is_too_large", t_a_match_of_34_items_says_that_it_is_too_large},
            {"a_linked_cash_match_of_32_items_fits", t_a_linked_cash_match_of_32_items_fits},
            {"a_linked_cash_match_of_33_items_names_the_one_missing", t_a_linked_cash_match_of_33_items_names_the_one_missing},
            {"a_linked_cash_match_of_34_items_names_both_missing", t_a_linked_cash_match_of_34_items_names_both_missing})
