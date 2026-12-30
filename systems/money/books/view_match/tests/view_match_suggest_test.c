#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/view_match/tests/view_match_bench.h"
#include "systems/money/books/view_match/tests/view_match_model.h"

enum {
    KIND_CARD = 1,
    KIND_FEE = 2,
    KIND_OUT = 4,
    KIND_OWN = 5,
    KIND_PAYOUT = 6,
    KIND_DEPOSIT = 7,
    NOON_S = 43200,
    CLERK = 7,
    SEEN_UTC = 1790000000,
    REPLY_BYTES = 16384
};

static const char crew_iban[] = "BG44EXMP40401012345678";
static const char ice_iban[] = "BG79EXMP40411012345678";
static const char print_iban[] = "BG17EXMP40421012345678";

static bool accounts(void) {
    vm_account_seed main_account = {.label = "main", .kind = BOOKS_ACCOUNT_BANK, .currency = VM_EUR, .opened = "2026-01-01"};
    vm_account_seed wallet = {.label = "wallet", .kind = BOOKS_ACCOUNT_ACQUIRER_WALLET, .currency = VM_EUR, .opened = "2026-01-01"};
    vm_statement_seed first = {.account = 1, .from = "2026-11-01", .until = "2026-11-30"};
    vm_statement_seed second = {.account = 2, .from = "2026-11-01", .until = "2026-11-30"};
    return vm_open() && vm_account(&main_account) == 1 && vm_account(&wallet) == 2 && vm_statement(&first) == 1 &&
           vm_statement(&second) == 2;
}

static uint32_t line(uint16_t statement, const char *booked, int64_t cents, uint8_t kind) {
    vm_line_seed seed = {.statement = statement, .booked = booked, .amount_cents = cents,
                         .seq = (uint16_t)(vm_book()->n_lines + 1u), .kind = kind};
    return vm_line(&seed);
}

static uint32_t paid(vm_line_seed seed) {
    seed.statement = 1;
    seed.seq = (uint16_t)(vm_book()->n_lines + 1u);
    if (seed.kind == 0u) seed.kind = KIND_OUT;
    return vm_line(&seed);
}

static bool put_number(money_invoices_record *record, const char *number) {
    money_invoices_slice *slice = vm_invoices();
    size_t bytes = strlen(number);
    money_invoices_text *ref = &record->text[MONEY_INVOICES_SLOT_NUMBER];
    if (bytes > UINT16_MAX || slice->text_used + bytes > MONEY_INVOICES_POOL_BYTES) return false;
    memcpy(slice->pool + slice->text_used, number, bytes);
    ref->offset = slice->text_used;
    ref->length = (uint16_t)bytes;
    ref->capacity = (uint16_t)bytes;
    slice->text_used += (uint32_t)bytes;
    return true;
}

static bool put_iban(money_invoices_record *record, const char *iban) {
    money_invoices_slice *slice = vm_invoices();
    size_t bytes = iban == NULL ? 0 : strlen(iban);
    money_invoices_iban *entry;
    if (bytes == 0) return true;
    if (bytes > INVOICES_IBAN_MAX || slice->n_ibans >= MONEY_INVOICES_IBANS_CAP) return false;
    entry = &slice->ibans[slice->n_ibans++];
    memcpy(entry->iban, iban, bytes);
    entry->length = (uint8_t)bytes;
    record->iban = (uint16_t)slice->n_ibans;
    return true;
}

static uint32_t invoice(int32_t gross_cents, const char *number, const char *iban) {
    money_invoices_slice *slice = vm_invoices();
    money_invoices_record *record;
    if (slice->n_records >= MONEY_INVOICES_CAP) return 0;
    record = &slice->records[slice->n_records++];
    memset(record, 0, sizeof *record);
    record->reader_state = INVOICES_READ;
    record->verdict = MONEY_INVOICES_VERDICT_INVOICE;
    record->kind = INVOICES_KIND_INVOICE;
    record->gross_cents = gross_cents;
    record->currency = VM_EUR;
    record->seen_utc = SEEN_UTC;
    if (!put_number(record, number) || !put_iban(record, iban)) return 0;
    return slice->n_records;
}

static void link_cash(uint32_t invoice_id, uint32_t entry) {
    vm_invoices()->records[invoice_id - 1u].paid_by = INVOICES_PAID_BY_LEDGER;
    vm_invoices()->records[invoice_id - 1u].paid_ref = entry;
}

static uint32_t request(int32_t cents, const char *iban, const char *day) {
    money_bank_bank *bank = vm_bank();
    money_bank_request *record;
    size_t bytes = strlen(iban);
    if (bank->n_requests >= MONEY_BANK_REQUESTS_CAP || bytes > BANK_IBAN_MAX) return 0;
    record = &bank->request[bank->n_requests++];
    memset(record, 0, sizeof *record);
    record->request = bank->n_requests;
    record->requested_by = CLERK;
    record->requested_utc = eutime_local_to_utc(vm_day(day), NOON_S, MONEY_BANK_UTC_OFFSET_S);
    record->amount_cents = cents;
    record->status = MONEY_BANK_REQUESTED;
    record->iban_len = (uint8_t)bytes;
    memcpy(record->iban, iban, bytes);
    return bank->n_requests;
}

static uint32_t cash(const char *night, int32_t signed_cents, uint8_t kind, uint8_t category) {
    vm_entry_seed seed = {.night = night, .direction = (uint8_t)(signed_cents < 0 ? LEDGER_SHARED_OUT : LEDGER_SHARED_IN),
                          .amount_cents = signed_cents < 0 ? -signed_cents : signed_cents, .category = category};
    uint32_t entry = vm_entry(&seed);
    if (entry == 0u) return 0;
    vm_ledger()->entries[entry - 1u].kind = kind;
    vm_ledger()->entries[entry - 1u].recorded_by = CLERK;
    return entry;
}

static bool same(core_str_t text, bool is_error, const model_reply *expected) {
    return !expected->silent && expected->is_error == is_error && expected->text.len == text.len &&
           memcmp(expected->text.ptr, text.ptr, text.len) == 0;
}

static const char *says(const books_answered *answered, bool *agrees) {
    static char kept[REPLY_BYTES];
    model_state state = {.book = vm_book(), .matches = vm_matches(), .ledger = vm_ledger(), .invoices = vm_invoices(),
                         .bank = vm_bank(), .venue = vm_venue(), .complete = true};
    model_call call = {.answered = answered};
    model_reply expected;
    core_str_t text;
    bool is_error = true;
    *agrees = false;
    if (vm_deliver(answered, "", 0, false) != EVTEST_OK || !vm_rendered(&text, &is_error)) return "";
    if (text.len >= sizeof kept) return "";
    memcpy(kept, text.ptr, text.len);
    kept[text.len] = 0;
    expected = match_model_answered(&state, &call);
    *agrees = same(text, is_error, &expected);
    return kept;
}

static books_answered month(uint8_t source, uint32_t items, uint32_t certain) {
    books_answered answered = vm_answered(VIEW_MATCH_TOOL_SUGGEST, BOOKS_OUTCOME_READ);
    answered.from_day = vm_day("2026-11-01");
    answered.to_day = vm_day("2026-11-30");
    answered.source = source;
    answered.count = items;
    answered.item = certain;
    return answered;
}

static bool holds(const char *text, const char *words) {
    return strstr(text, words) != NULL;
}

static bool before(const char *text, const char *first, const char *second) {
    const char *early = strstr(text, first);
    const char *late = strstr(text, second);
    return early != NULL && late != NULL && early < late;
}

static bool transfers(void) {
    if (!accounts() || line(1, "2026-11-04", 50000, KIND_OWN) != 1 || line(2, "2026-11-05", -50000, KIND_OWN) != 2) {
        return false;
    }
    if (line(1, "2026-11-10", 7000, KIND_OWN) != 3 || line(2, "2026-11-09", -7000, KIND_OWN) != 4) return false;
    return line(2, "2026-11-12", -7000, KIND_OWN) == 5;
}

static void t_one_counterpart_is_certain_and_two_are_maybes_in_order(ctest_t *test) {
    books_answered answered = month(BOOKS_FROM_BANK, 5, 2);
    bool agrees = false;
    const char *text;
    CHECK(test, transfers());
    text = says(&answered, &agrees);
    CHECK(test, agrees);
    CHECK(test, holds(text, "Suggestions 2026-11: 5 items, 2 certain.\n"));
    CHECK(test, holds(text, "  -> certain: line 2 of wallet (R1 own transfer) | match {\"line_ids\":[1,2]"));
    CHECK(test, holds(text, "  -> certain: line 1 of main (R1 own transfer) | match {\"line_ids\":[1,2]"));
    CHECK(test, holds(text, "  -> maybe: line 4 of wallet (R1 own transfer) | match {\"line_ids\":[4,3]"));
    CHECK(test, holds(text, "  -> maybe: line 5 of wallet (R1 own transfer) | match {\"line_ids\":[3,5]"));
    CHECK(test, before(text, "  -> maybe: line 4 of wallet", "  -> maybe: line 5 of wallet"));
    CHECK(test, !holds(text, "no suggestion"));
}

static bool fees(void) {
    vm_line_seed fee = {.booked = "2026-11-16", .amount_cents = -30, .kind = KIND_FEE, .name = "Example Bank",
                        .reference = "Transfer"};
    vm_line_seed bare = {.booked = "2026-11-23", .amount_cents = -999};
    return accounts() && paid(fee) == 1 && paid(bare) == 2;
}

static void t_a_fee_row_is_certain_and_a_bare_payment_has_no_suggestion(ctest_t *test) {
    books_answered answered = month(BOOKS_FROM_BANK, 2, 1);
    bool agrees = false;
    const char *text;
    CHECK(test, fees());
    text = says(&answered, &agrees);
    CHECK(test, agrees);
    CHECK(test, holds(text, "  -> certain: reason fee (R3 fee row) | match {\"line_ids\":[1]"));
    CHECK(test, before(text, "(R3 fee row)", "  -> no suggestion\n"));
}

static bool requests(void) {
    vm_line_seed advance = {.booked = "2026-11-18", .amount_cents = -2500, .name = "Crew", .reference = "Advance",
                            .party_account = crew_iban};
    vm_line_seed taxi = {.booked = "2026-11-19", .amount_cents = -1800, .name = "Crew", .reference = "Taxi",
                         .party_account = crew_iban};
    if (!accounts() || paid(advance) != 1 || paid(taxi) != 2) return false;
    if (request(2500, crew_iban, "2026-11-10") != 1 || request(1800, crew_iban, "2026-11-11") != 2) return false;
    return request(1800, crew_iban, "2026-11-12") == 3 && request(2500, crew_iban, "2026-10-01") == 4;
}

static void t_one_request_by_iban_is_certain_and_two_equal_ones_tie(ctest_t *test) {
    books_answered answered = month(BOOKS_FROM_BANK, 2, 1);
    bool agrees = false;
    const char *text;
    CHECK(test, requests());
    text = says(&answered, &agrees);
    CHECK(test, agrees);
    CHECK(test, holds(text, "  -> certain: request 1 (R5 payment request by IBAN) | match {\"line_ids\":[1],\"request_ids\":[1]"));
    CHECK(test, holds(text, "  -> maybe: request 2 (R5 payment request by IBAN) | match {\"line_ids\":[2],\"request_ids\":[2]"));
    CHECK(test, holds(text, "  -> maybe: request 3 (R5 payment request by IBAN) | match {\"line_ids\":[2],\"request_ids\":[3]"));
    CHECK(test, before(text, "  -> maybe: request 2", "  -> maybe: request 3"));
    CHECK(test, !holds(text, "request 4"));
}

static bool invoice_lines(void) {
    vm_line_seed ice = {.booked = "2026-11-20", .amount_cents = -24580, .name = "Example Ice Ltd", .reference = "Ice",
                        .party_account = ice_iban};
    vm_line_seed posters = {.booked = "2026-11-21", .amount_cents = -10000, .name = "Example Print Ltd",
                            .reference = "Posters", .party_account = print_iban};
    vm_line_seed glass = {.booked = "2026-11-22", .amount_cents = -3300, .name = "Example Glass Ltd",
                          .reference = "Payment of invoice 0000004711"};
    return accounts() && paid(ice) == 1 && paid(posters) == 2 && paid(glass) == 3;
}

static bool invoices(void) {
    if (!invoice_lines() || invoice(24580, "1234", ice_iban) != 1 || invoice(6000, "P-1", print_iban) != 2) return false;
    if (invoice(2500, "P-2", print_iban) != 3 || invoice(4000, "P-3", print_iban) != 4) return false;
    return invoice(3300, "INV-4711", NULL) == 5;
}

static void t_invoices_match_whole_in_part_and_by_number(ctest_t *test) {
    books_answered answered = month(BOOKS_FROM_BANK, 3, 0);
    bool agrees = false;
    const char *text;
    CHECK(test, invoices());
    text = says(&answered, &agrees);
    CHECK(test, agrees);
    CHECK(test, holds(text, "  -> maybe: invoice 1, 245.80 EUR open (R6 invoice by IBAN) | match {\"line_ids\":[1],\"invoice_ids\":[1]"));
    CHECK(test, holds(text, "  -> maybe: invoices 2 + 4, 100.00 EUR open (R6 invoice by IBAN) | match {\"line_ids\":[2],\"invoice_ids\":[2,4]"));
    CHECK(test, holds(text, "  -> maybe: invoice 5, 33.00 EUR open (R7 invoice number in the reference)"));
    CHECK(test, !holds(text, "invoices 2 + 3"));
}

static bool open_invoices(uint32_t before, uint32_t count) {
    for (uint32_t made = before + 1u; made <= count; made++) {
        if (invoice(100, "O-1", ice_iban) != made) return false;
    }
    return true;
}

static bool unpaid_ice(uint32_t count) {
    vm_line_seed ice = {.booked = "2026-11-20", .amount_cents = -24580, .name = "Example Ice Ltd", .party_account = ice_iban};
    return accounts() && paid(ice) == 1 && open_invoices(0, count);
}

static void t_open_invoices_that_no_sum_was_searched_in_are_counted(ctest_t *test) {
    static const char one[] = "  -> no suggestion\n  -> 1 more open invoice of this IBAN not searched for a sum; only the 16 oldest are.\n";
    static const char many[] = "  -> no suggestion\n  -> 24 more open invoices of this IBAN not searched for a sum; only the 16 oldest are.\n";
    books_answered answered = month(BOOKS_FROM_BANK, 1, 0);
    bool agrees = false;
    CHECK(test, unpaid_ice(16));
    CHECK(test, !holds(says(&answered, &agrees), "not searched"));
    CHECK(test, agrees);
    CHECK(test, open_invoices(16, 17));
    CHECK(test, holds(says(&answered, &agrees), one));
    CHECK(test, agrees);
    CHECK(test, open_invoices(17, 40));
    CHECK(test, holds(says(&answered, &agrees), many));
    CHECK(test, agrees);
}

static bool equal_requests(uint32_t before, uint32_t count) {
    for (uint32_t made = before + 1u; made <= count; made++) {
        if (request(1800, crew_iban, "2026-11-11") != made) return false;
    }
    return true;
}

static bool taxi_requests(uint32_t count) {
    vm_line_seed taxi = {.booked = "2026-11-19", .amount_cents = -1800, .name = "Crew", .party_account = crew_iban};
    return accounts() && paid(taxi) == 1 && equal_requests(0, count);
}

static void t_suggestions_past_the_fourth_are_counted(ctest_t *test) {
    books_answered answered = month(BOOKS_FROM_BANK, 1, 0);
    bool agrees = false;
    CHECK(test, taxi_requests(4));
    CHECK(test, !holds(says(&answered, &agrees), "not shown"));
    CHECK(test, agrees);
    CHECK(test, equal_requests(4, 5));
    CHECK(test, holds(says(&answered, &agrees), "\n  -> 1 more suggestion not shown.\n"));
    CHECK(test, agrees);
}

static void t_nine_equal_requests_show_four_maybes_and_count_five(ctest_t *test) {
    books_answered answered = month(BOOKS_FROM_BANK, 1, 0);
    bool agrees = false;
    const char *text;
    CHECK(test, taxi_requests(9));
    text = says(&answered, &agrees);
    CHECK(test, agrees);
    CHECK(test, holds(text, "\n  -> 5 more suggestions not shown.\n"));
    CHECK(test, !holds(text, "certain: "));
}

static bool card_and_deposit(void) {
    uint8_t through = LEDGER_SHARED_CATEGORY_PASS_THROUGH;
    bankbook_line *card;
    if (!accounts() || line(2, "2026-11-08", 120000, KIND_CARD) != 1) return false;
    card = &vm_book()->lines[0];
    card->line.flags = BOOKS_LINE_AGGREGATE;
    card->line.value_day = vm_day("2026-11-07");
    card->line.rows = 12;
    if (line(1, "2026-11-12", 30000, KIND_DEPOSIT) != 2) return false;
    if (cash("2026-11-11", -30000, LEDGER_SHARED_KIND_TRANSFER, through) != 1) return false;
    return line(1, "2026-11-29", -12000, KIND_PAYOUT) == 3;
}

static void t_card_deposit_and_transit_explain_their_lines(ctest_t *test) {
    books_answered answered = month(BOOKS_FROM_BANK, 3, 2);
    bool agrees = false;
    const char *text;
    CHECK(test, card_and_deposit());
    text = says(&answered, &agrees);
    CHECK(test, agrees);
    CHECK(test, holds(text, " | sum of 12 rows | night 2026-11-07\n"));
    CHECK(test, holds(text, "  -> certain: reason card_income night 2026-11-07 (R4 card settlement)"));
    CHECK(test, holds(text, "  -> certain: cash entry 1 (R2 cash deposit) | match {\"line_ids\":[2],\"cash_ids\":[1]"));
    CHECK(test, holds(text, "  -> maybe: reason own_transfer (R1 in transit)"));
}

static bool cash_month(void) {
    uint8_t expense = LEDGER_SHARED_KIND_EXPENSE, supplies = LEDGER_SHARED_CATEGORY_SUPPLIES;
    if (!accounts() || cash("2026-11-20", -3000, expense, supplies) != 1) return false;
    if (invoice(1000, "S1", NULL) != 1 || invoice(2000, "S2", NULL) != 2) return false;
    link_cash(1, 1);
    link_cash(2, 1);
    if (cash("2026-11-21", -450, LEDGER_SHARED_KIND_CORRECTION, LEDGER_SHARED_CATEGORY_COUNT_RECONCILIATION) != 2) {
        return false;
    }
    if (cash("2026-11-22", -6000, LEDGER_SHARED_KIND_TRANSFER, LEDGER_SHARED_CATEGORY_STAFF_ADVANCE) != 3) return false;
    return cash("2026-11-23", -1200, expense, supplies) == 4;
}

static void t_cash_entries_follow_their_links_and_kinds(ctest_t *test) {
    books_answered answered = month(BOOKS_FROM_CASH, 4, 2);
    bool agrees = false;
    const char *text;
    CHECK(test, cash_month());
    text = says(&answered, &agrees);
    CHECK(test, agrees);
    CHECK(test, holds(text, "Cash 1 | night 2026-11-20 | out 30.00 EUR | "));
    CHECK(test, holds(text, "  -> certain: invoices 1 + 2, 30.00 EUR open (R8 cash entry linked to invoices) | match {\"cash_ids\":[1]"));
    CHECK(test, holds(text, "  -> certain: reason count_difference (R9 cash correction)"));
    CHECK(test, holds(text, "  -> maybe: reason undocumented shift_pay night 2026-11-22 (R9 staff advance)"));
    CHECK(test, before(text, "(R9 staff advance)", "  -> no suggestion\n"));
}

static void t_a_partly_matched_line_shows_its_share(ctest_t *test) {
    books_answered answered = month(BOOKS_FROM_BANK, 1, 0);
    recon_member given[2] = {{.ref = 1, .kind = BOOKS_MEMBER_LINE, .amount_cents = -12500},
                             {.kind = BOOKS_MEMBER_REASON, .reason = BOOKS_REASON_FEE, .amount_cents = 12500}};
    bool agrees = false;
    const char *text;
    CHECK(test, accounts() && line(1, "2026-11-05", -12500, KIND_OUT) == 1);
    CHECK(test, vm_match_of(given, 2) == 1);
    vm_matches()->line_allocated[0] = -5000;
    text = says(&answered, &agrees);
    CHECK(test, agrees);
    CHECK(test, holds(text, "partly matched "));
}

static void t_two_made_matches_list_each_line(ctest_t *test) {
    books_answered answered = vm_answered(VIEW_MATCH_TOOL_MATCH, BOOKS_OUTCOME_DONE);
    bool agrees = false;
    const char *text;
    CHECK(test, accounts() && line(1, "2026-11-05", -12500, KIND_OUT) == 1 && line(1, "2026-11-06", -2500, KIND_OUT) == 2);
    answered.status = 1;
    answered.count = 2;
    answered.reason = BOOKS_REASON_FEE;
    answered.match = vm_transfer(1, 12500, vm_day("2026-11-01"));
    CHECK(test, vm_transfer(2, 2500, vm_day("2026-11-01")) == answered.match + 1u);
    text = says(&answered, &agrees);
    CHECK(test, agrees);
    CHECK(test, holds(text, "Made 2 matches:\n"));
    CHECK(test, before(text, "Match 1: line 1 ", "Match 2: line 2 "));
    CHECK(test, holds(text, ", reason fee\n"));
}

static void t_a_correction_with_linked_invoices_is_maybe(ctest_t *test) {
    books_answered answered = month(BOOKS_FROM_CASH, 1, 0);
    bool agrees = false;
    const char *text;
    CHECK(test, accounts() &&
                    cash("2026-11-21", -450, LEDGER_SHARED_KIND_CORRECTION, LEDGER_SHARED_CATEGORY_COUNT_RECONCILIATION) == 1);
    CHECK(test, invoice(400, "C1", NULL) == 1);
    link_cash(1, 1);
    text = says(&answered, &agrees);
    CHECK(test, agrees);
    CHECK(test, holds(text, "  -> maybe: reason count_difference (R9 cash correction with linked invoices)"));
}

CTEST_SUITE("view_match_suggest",
            {"one_counterpart_is_certain_and_two_are_maybes_in_order", t_one_counterpart_is_certain_and_two_are_maybes_in_order},
            {"a_fee_row_is_certain_and_a_bare_payment_has_no_suggestion",
             t_a_fee_row_is_certain_and_a_bare_payment_has_no_suggestion},
            {"one_request_by_iban_is_certain_and_two_equal_ones_tie", t_one_request_by_iban_is_certain_and_two_equal_ones_tie},
            {"invoices_match_whole_in_part_and_by_number", t_invoices_match_whole_in_part_and_by_number},
            {"open_invoices_that_no_sum_was_searched_in_are_counted", t_open_invoices_that_no_sum_was_searched_in_are_counted},
            {"suggestions_past_the_fourth_are_counted", t_suggestions_past_the_fourth_are_counted},
            {"nine_equal_requests_show_four_maybes_and_count_five", t_nine_equal_requests_show_four_maybes_and_count_five},
            {"card_deposit_and_transit_explain_their_lines", t_card_deposit_and_transit_explain_their_lines},
            {"cash_entries_follow_their_links_and_kinds", t_cash_entries_follow_their_links_and_kinds},
            {"a_correction_with_linked_invoices_is_maybe", t_a_correction_with_linked_invoices_is_maybe},
            {"a_partly_matched_line_shows_its_share", t_a_partly_matched_line_shows_its_share},
            {"two_made_matches_list_each_line", t_two_made_matches_list_each_line})
