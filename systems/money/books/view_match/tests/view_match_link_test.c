#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/view_match/tests/view_match_bench.h"

enum { REPLY_BYTES = 8192, TAIL_BYTES = 32 };

static bool world(void) {
    vm_account_seed main_account = {.label = "main", .kind = BOOKS_ACCOUNT_BANK, .currency = VM_EUR, .opened = "2026-01-01"};
    vm_statement_seed statement = {.account = 1, .from = "2026-11-01", .until = "2026-11-30", .n_lines = 1};
    vm_line_seed line = {.statement = 1, .booked = "2026-11-05", .amount_cents = 12500, .seq = 1, .kind = 1,
                         .name = "Sample Supplier", .reference = "ref 7"};
    return vm_open() && vm_account(&main_account) == 1 && vm_statement(&statement) == 1 && vm_line(&line) == 1;
}

static const char *says(const books_answered *answered, const char *tail) {
    bool is_error = false;
    static char kept[REPLY_BYTES];
    core_str_t text;
    if (vm_deliver(answered, tail, (uint32_t)strlen(tail), false) != EVTEST_OK || !vm_rendered(&text, &is_error)) return "(no reply)";
    memcpy(kept, text.ptr, text.len);
    kept[text.len] = 0;
    return kept;
}

static uint32_t paid_out(void) {
    vm_entry_seed seed = {.night = "2026-11-04", .direction = LEDGER_SHARED_OUT, .amount_cents = 4200,
                          .category = LEDGER_SHARED_CATEGORY_DELIVERY_HANDLING, .counterparty = "Sample Courier"};
    return vm_entry(&seed);
}

static bool put_number(money_invoices_record *record, const char *number) {
    money_invoices_slice *slice = vm_invoices();
    size_t bytes = strlen(number);
    money_invoices_text *ref = &record->text[MONEY_INVOICES_SLOT_NUMBER];
    if (slice->text_used + bytes > MONEY_INVOICES_POOL_BYTES) return false;
    memcpy(slice->pool + slice->text_used, number, bytes);
    ref->offset = slice->text_used;
    ref->length = (uint16_t)bytes;
    ref->capacity = (uint16_t)bytes;
    slice->text_used += (uint32_t)bytes;
    return true;
}

static uint32_t numbered_invoice(int32_t gross_cents) {
    money_invoices_record *record = &vm_invoices()->records[0];
    memset(record, 0, sizeof *record);
    record->gross_cents = gross_cents;
    record->currency = VM_EUR;
    record->verdict = MONEY_INVOICES_VERDICT_INVOICE;
    vm_invoices()->n_records = 1;
    vm_matches()->invoice_allocated[0] = gross_cents;
    return put_number(record, "INV-0042") ? 1u : 0u;
}

static uint32_t cash_invoice_match(void) {
    recon_member given[2] = {{.ref = 1, .kind = BOOKS_MEMBER_CASH, .amount_cents = -4200},
                             {.ref = 1, .kind = BOOKS_MEMBER_INVOICE, .amount_cents = -4200}};
    if (paid_out() != 1u || numbered_invoice(4200) != 1u) return 0;
    vm_matches()->cash_allocated[0] = -4200;
    return vm_match_of(given, 2);
}

static uint32_t request_match(void) {
    money_bank_bank *bank = vm_bank();
    recon_member given[2] = {{.ref = 1, .kind = BOOKS_MEMBER_LINE, .amount_cents = 12500},
                             {.ref = 1, .kind = BOOKS_MEMBER_REQUEST, .amount_cents = 12500}};
    memset(&bank->request[0], 0, sizeof bank->request[0]);
    bank->request[0].request = 1;
    bank->request[0].amount_cents = 12500;
    bank->request[0].status = MONEY_BANK_REQUESTED;
    bank->n_requests = 1;
    return vm_match_of(given, 2);
}

static void t_a_cash_matched_invoice_notes_its_new_link(ctest_t *test) {
    books_answered answered = vm_answered(VIEW_MATCH_TOOL_MATCH, BOOKS_OUTCOME_DONE);
    char tail[TAIL_BYTES];
    CHECK(test, world());
    answered.count = 2;
    answered.match = cash_invoice_match();
    CHECK_EQ_U64(test, answered.match, 1);
    (void)snprintf(tail, sizeof tail, "00000000\n%08x\n", PLANNER_NOTE_CASH);
    CHECK_EQ_STR(test, says(&answered, tail),
                 "Matched 2 items as match 1: money -42.00 EUR, explained by invoice 1.\n"
                 "Cash 1 | night 2026-11-04 | out 42.00 EUR | delivery_handling | Sample Courier | matched (match 1)\n"
                 "Invoice 1 | (supplier not read) | INV-0042 | 42.00 EUR | now 0.00 EUR open\n"
                 "Invoice 1 is now linked to cash entry 1.\n");
}

static void t_a_matched_request_notes_it_is_paid(ctest_t *test) {
    books_answered answered = vm_answered(VIEW_MATCH_TOOL_MATCH, BOOKS_OUTCOME_DONE);
    char tail[TAIL_BYTES];
    CHECK(test, world());
    answered.count = 2;
    answered.match = request_match();
    (void)snprintf(tail, sizeof tail, "00000000\n%08x\n", PLANNER_NOTE_PAID);
    CHECK_EQ_STR(test, says(&answered, tail),
                 "Matched 2 items as match 1: money 125.00 EUR, explained by request 1.\n"
                 "Line 1 | 2026-11-05 | main | 125.00 EUR | card_settlement | Sample Supplier | ref 7 | matched (match 1)\n"
                 "Request 1 | 125.00 EUR | requested\n"
                 "Request 1 is now marked paid.\n");
}

static void t_a_dissolved_cash_link_names_its_cash_entry(ctest_t *test) {
    books_answered answered = vm_answered(VIEW_MATCH_TOOL_UNMATCH, BOOKS_OUTCOME_DONE);
    char tail[TAIL_BYTES];
    CHECK(test, world());
    answered.count = 2;
    answered.match = cash_invoice_match();
    vm_matches()->matches[0].flags |= RECON_MATCH_DISSOLVED;
    vm_matches()->invoice_allocated[0] = 0;
    vm_matches()->cash_allocated[0] = 0;
    (void)snprintf(tail, sizeof tail, "00000000\n%08x\n", PLANNER_NOTE_CASH);
    CHECK_EQ_STR(test, says(&answered, tail),
                 "Dissolved match 1.\n"
                 "Cash 1 | night 2026-11-04 | out 42.00 EUR | delivery_handling | Sample Courier | unmatched\n"
                 "Invoice 1 | (supplier not read) | INV-0042 | 42.00 EUR | now 42.00 EUR open\n"
                 "Removed the payment link of invoice 1 (cash entry 1, match 1).\n");
}

static void t_an_unmatch_in_a_closed_month_is_refused(ctest_t *test) {
    books_answered answered = vm_answered(VIEW_MATCH_TOOL_UNMATCH, BOOKS_OUTCOME_REFUSED);
    answered.refusal = PLANNER_FAIL_CLOSED;
    answered.month_day = vm_day("2026-10-01");
    CHECK(test, world());
    CHECK_EQ_STR(test, vm_says(&answered), "Refused: 2026-10 is closed; reopen it first. Nothing changed.\n");
}

static const char *void_rejected(uint8_t reject) {
    static books_answered answered;
    answered = vm_answered(VIEW_MATCH_TOOL_VOID, BOOKS_OUTCOME_REFUSED);
    answered.refusal = PLANNER_FAIL_REJECTED;
    answered.reopens = reject;
    answered.what = BOOKS_VOID_LINE;
    answered.subject = 1;
    answered.month_day = vm_day("2026-11-01");
    return vm_says(&answered);
}

static void t_a_void_the_bank_book_rejects_says_why(ctest_t *test) {
    CHECK(test, world());
    CHECK_EQ_STR(test, void_rejected(BOOKS_BANKBOOK_REJECT_VOIDED), "Refused: line 1 is already voided; nothing changed.\n");
    CHECK_EQ_STR(test, void_rejected(BOOKS_BANKBOOK_REJECT_CLOSED),
                 "Refused: 2026-11 is closed; reopen it first. Nothing changed.\n");
    CHECK_EQ_STR(test, void_rejected(BOOKS_BANKBOOK_REJECT_BAD_FIELD),
                 "Refused: the line is not valid (a field outside its limits); nothing changed.\n");
}

static void t_a_cash_move_not_made_lists_the_cash_entry(ctest_t *test) {
    books_answered answered = vm_answered(VIEW_MATCH_TOOL_APPLY, BOOKS_OUTCOME_DONE);
    uint32_t item = 0u | (uint32_t)PLANNER_CODE_CASH << 14;
    char tail[TAIL_BYTES];
    CHECK(test, world());
    CHECK_EQ_U64(test, paid_out(), 1);
    answered.month_day = vm_day("2026-11-01");
    answered.count = 1;
    answered.item = 1;
    (void)snprintf(tail, sizeof tail, "%08x %08x\n", item, 0x80000000u | (uint32_t)PLANNER_FAIL_VOIDED << 21);
    CHECK_EQ_STR(test, says(&answered, tail),
                 "Applied certain suggestions for 2026-11: 0 matches made, 1 not made.\n"
                 "Not made: line 1 125.00 EUR, cash 1 -42.00 EUR: line 1 is voided.\n"
                 "Still unmatched in 2026-11: 1 bank line, 125.00 EUR; 1 cash entry, 42.00 EUR.\n");
}

static void t_a_sum_past_the_limit_is_said_and_not_shown_in_part(ctest_t *test) {
    vm_line_seed huge = {.statement = 1, .booked = "2026-11-12", .amount_cents = INT64_MAX, .seq = 41, .name = "Huge",
                         .reference = "", .party_account = ""};
    books_answered answered = vm_answered(VIEW_MATCH_TOOL_APPLY, BOOKS_OUTCOME_DONE);
    CHECK(test, world());
    CHECK(test, vm_line(&huge) != 0u && vm_line(&huge) != 0u);
    answered.month_day = vm_day("2026-11-01");
    CHECK_EQ_STR(test, says(&answered, ""),
                 "No certain suggestions for 2026-11.\n"
                 "Still unmatched in 2026-11: could not be added up.\n");
}

CTEST_SUITE("view_match_link",
            {"a_sum_past_the_limit_is_said_and_not_shown_in_part", t_a_sum_past_the_limit_is_said_and_not_shown_in_part},
            {"a_cash_matched_invoice_notes_its_new_link", t_a_cash_matched_invoice_notes_its_new_link},
            {"a_matched_request_notes_it_is_paid", t_a_matched_request_notes_it_is_paid},
            {"a_dissolved_cash_link_names_its_cash_entry", t_a_dissolved_cash_link_names_its_cash_entry},
            {"an_unmatch_in_a_closed_month_is_refused", t_an_unmatch_in_a_closed_month_is_refused},
            {"a_void_the_bank_book_rejects_says_why", t_a_void_the_bank_book_rejects_says_why},
            {"a_cash_move_not_made_lists_the_cash_entry", t_a_cash_move_not_made_lists_the_cash_entry})
