#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/view_export/tests/view_export_world.h"

enum {
    CENTS = 100,
    SALARY_CENTS = 1000,
    CASH_MATCHES = 9,
    MOST_MATCHES = RECON_SUBJECT_MATCHES_MAX,
    VOIDED = 64,
    LIVE = 70,
    FIRST_FILE = 1000,
    TEXT_BYTES = 4096,
    NOTE_BYTES = 150,
    THIRTEENTH = 13,
    TWELVE_NOTES = 1917,
    LAST_NOTE_WITH_ROOM = 120
};

static bool november(void) {
    if (!export_open() || export_account("main", EXPORT_EUR, NULL) != 1 || export_account("side", EXPORT_EUR, NULL) != 2) return false;
    export_closed("2026-11-01", export_utc("2026-12-09", 64800), NULL);
    return true;
}

static uint32_t expense(int32_t cents) {
    export_entry_seed seed = {.night = "2026-11-06", .direction = LEDGER_SHARED_OUT, .amount_cents = cents,
                              .kind = world_ledger_kind("expense"), .category = world_category("supplies")};
    return export_entry(&seed);
}

static uint32_t transfer(uint8_t account, int64_t cents) {
    export_line_seed seed = {.account = account, .kind = world_line_kind("transfer_out"), .rows = 1, .booked = "2026-11-05",
                             .amount_cents = cents, .balance_cents = BANKBOOK_NO_BALANCE};
    uint32_t line = export_line(&seed);
    export_allocate(line, cents);
    return line;
}

static uint32_t settle(uint8_t kind, uint32_t ref, uint8_t reason, int64_t cents) {
    uint32_t match = export_match("2026-11-01", RECON_MATCH_BALANCED);
    export_member(match, &(recon_member){.kind = kind, .ref = ref, .night = export_day("2026-11-06"), .amount_cents = -cents});
    export_member(match, &(recon_member){.kind = BOOKS_MEMBER_REASON, .reason = reason, .amount_cents = cents});
    return match;
}

static void settle_often(uint32_t line, uint32_t times, uint8_t reason) {
    for (uint32_t place = 0; place < times; place++) (void)settle(BOOKS_MEMBER_LINE, line, reason, CENTS);
}

static uint32_t expense_with_a_late_document(void) {
    uint32_t entry = expense((CASH_MATCHES - 1) * CENTS + SALARY_CENTS);
    for (uint32_t place = 1; place < CASH_MATCHES; place++) (void)settle(BOOKS_MEMBER_CASH, entry, BOOKS_REASON_UNDOCUMENTED, CENTS);
    (void)settle(BOOKS_MEMBER_CASH, entry, BOOKS_REASON_SALARY, SALARY_CENTS);
    return entry;
}

static void t_an_expense_with_its_document_in_the_ninth_match_is_exported(ctest_t *test) {
    CHECK(test, november());
    CHECK_EQ_U64(test, expense_with_a_late_document(), 1);
    CHECK_EQ_STR(test, world_part(BOOKS_PART_CASH, 0),
                 "night;direction;amount;kind;category;counterparty;document\n"
                 "2026-11-06;out;18.00;expense;supplies;;no document + no document + no document + no document + no document + "
                 "no document + no document + no document + salary\n"
                 "night;count;counted;book;difference\n"
                 ";;-8.00;;;cash without documents;\n");
    CHECK_EQ_STR(test, export_row(world_part(BOOKS_PART_MANIFEST, 0), 7),
                 "Part cash: 1 entry, 0 counts, cash without documents -8.00 EUR.");
}

static void t_every_matched_expense_is_a_line_or_in_the_total(ctest_t *test) {
    static const char *const listed[] = {"", ";out;18.00;", "", ";out;7.00;"};
    uint32_t documented;
    CHECK(test, november());
    (void)expense_with_a_late_document();
    (void)settle(BOOKS_MEMBER_CASH, expense(500), BOOKS_REASON_UNDOCUMENTED, 500);
    documented = expense(700);
    (void)settle(BOOKS_MEMBER_CASH, documented, BOOKS_REASON_SALARY, 700);
    CHECK_EQ_U64(test, documented, 3);
    for (uint32_t entry = 1; entry <= documented; entry += 2) {
        CHECK(test, strstr(world_part(BOOKS_PART_CASH, 0), listed[entry]) != NULL);
    }
    CHECK(test, strstr(world_part(BOOKS_PART_CASH, 0), ";out;5.00;") == NULL);
    CHECK(test, strstr(world_part(BOOKS_PART_CASH, 0), ";;-13.00;;;cash without documents;") != NULL);
    CHECK_EQ_STR(test, export_row(world_part(BOOKS_PART_MANIFEST, 0), 7),
                 "Part cash: 2 entries, 0 counts, cash without documents -13.00 EUR.");
}

static void put_text(char *text, const char *more) {
    size_t used = strlen(text);
    (void)snprintf(text + used, TEXT_BYTES - used, "%s", more);
}

static void put_number(char *text, const char *before, uint32_t value) {
    size_t used = strlen(text);
    (void)snprintf(text + used, TEXT_BYTES - used, "%s%u", before, (unsigned)value);
}

static void t_a_bank_line_names_every_match_it_has(ctest_t *test) {
    static char expected[TEXT_BYTES];
    CHECK(test, november());
    settle_often(transfer(1, -MOST_MATCHES * CENTS), MOST_MATCHES, 0);
    expected[0] = 0;
    put_text(expected, "main;2026-11-05;2026-11-05;-255.00;;;;;0;transfer_out;1;1");
    for (uint32_t match = 2; match <= MOST_MATCHES; match++) put_number(expected, " ", match);
    put_text(expected, ";");
    CHECK(test, strncmp(export_row(world_part(BOOKS_PART_BANK_LINES, 0), 1), expected, strlen(expected)) == 0);
}

static void t_a_fee_in_the_thirty_fourth_match_is_explained(ctest_t *test) {
    uint32_t line;
    CHECK(test, november());
    line = transfer(1, -34 * CENTS);
    for (uint32_t place = 0; place < 33; place++) {
        export_member(export_match("2026-11-01", RECON_MATCH_BALANCED), &(recon_member){.kind = BOOKS_MEMBER_LINE, .ref = line});
    }
    settle_often(line, 1, BOOKS_REASON_FEE);
    CHECK(test, strstr(export_row(world_part(BOOKS_PART_BANK_LINES, 0), 1), " 33 34;fee") != NULL);
}

static void t_an_invoice_finds_its_money_in_the_fifth_match(ctest_t *test) {
    export_invoice_seed seed = {.issued = "2026-11-02", .number = "7", .gross_cents = 500, .currency = EXPORT_EUR,
                                .kind = INVOICES_KIND_INVOICE};
    recon_member paid = {.kind = BOOKS_MEMBER_INVOICE};
    uint32_t match;
    CHECK(test, november());
    paid.ref = export_invoice(&seed);
    for (uint32_t place = 0; place < 4; place++) export_member(export_match("2026-11-01", 0), &paid);
    match = export_match("2026-11-01", RECON_MATCH_BALANCED);
    export_member(match, &(recon_member){.kind = BOOKS_MEMBER_CASH, .ref = expense(500)});
    export_member(match, &paid);
    CHECK(test, strstr(export_row(world_part(BOOKS_PART_PURCHASES, 0), 1), ";5.00;EUR;5.00;cash;1;") != NULL);
}

static void t_an_own_transfer_in_the_fifth_match_is_a_pair(ctest_t *test) {
    uint32_t theirs;
    CHECK(test, november());
    settle_often(transfer(1, -5 * CENTS), 1, BOOKS_REASON_OWN_TRANSFER);
    theirs = transfer(2, 5 * CENTS);
    settle_often(theirs, 4, BOOKS_REASON_FEE);
    settle_often(theirs, 1, BOOKS_REASON_OWN_TRANSFER);
    CHECK_EQ_STR(test, export_row(world_part(BOOKS_PART_BANK_LINES, 0), 1),
                 "main;2026-11-05;2026-11-05;-5.00;;;;;0;transfer_out;1;1;own transfer side");
}

static void add_statements(uint32_t count, uint8_t void_reason) {
    for (uint32_t place = 0; place < count; place++) {
        uint32_t file = FIRST_FILE + export_book()->n_statements + 1u;
        uint16_t statement = export_statement(1, "2026-11-30", (int64_t)file, file);
        export_book()->statements[statement - 1u].void_reason = void_reason;
    }
}

static void t_a_statement_after_many_voided_ones_is_kept(ctest_t *test) {
    CHECK(test, november());
    add_statements(VOIDED, 1);
    add_statements(1, 0);
    CHECK_EQ_STR(test, export_row(world_part(BOOKS_PART_FILES, 0), 1), "bank;1065;;;01-bank/main-2026-11-s65.bin");
    CHECK_EQ_STR(test, export_row(world_part(BOOKS_PART_MANIFEST, 0), 3), "Part files: 1 file.");
    CHECK_EQ_STR(test, export_row(world_part(BOOKS_PART_MANIFEST, 0), 8),
                 "Account 1 main | EUR | IBAN none | statements 65 | closing 10.65 EUR on 2026-11-30");
}

static void t_every_statement_has_its_file_and_the_last_one_closes(ctest_t *test) {
    static char expected[TEXT_BYTES];
    CHECK(test, november());
    add_statements(LIVE, 0);
    expected[0] = 0;
    put_text(expected, "Account 1 main | EUR | IBAN none | statements 1");
    for (uint32_t statement = 2; statement <= LIVE; statement++) put_number(expected, ", ", statement);
    put_text(expected, " | closing 10.70 EUR on 2026-11-30");
    CHECK_EQ_STR(test, export_row(world_part(BOOKS_PART_MANIFEST, 0), 8), expected);
    CHECK_EQ_STR(test, export_row(world_part(BOOKS_PART_MANIFEST, 0), 3), "Part files: 70 files.");
    CHECK_EQ_U64(test, export_rows(world_part(BOOKS_PART_FILES, 0)), LIVE + 1u);
    for (uint32_t statement = 1; statement <= LIVE; statement++) {
        expected[0] = 0;
        put_number(expected, "bank;", FIRST_FILE + statement);
        put_number(expected, ";;;01-bank/main-2026-11-s", statement);
        put_text(expected, ".bin");
        CHECK_EQ_STR(test, export_row(world_part(BOOKS_PART_FILES, 0), statement), expected);
    }
}

static const char *explanation_of(uint32_t matches, size_t thirteenth_note) {
    char note[NOTE_BYTES + 1];
    uint32_t line;
    if (!november()) return "";
    line = transfer(1, -(int64_t)matches * CENTS);
    memset(note, 'n', NOTE_BYTES);
    note[NOTE_BYTES] = 0;
    for (uint32_t place = 1; place <= matches; place++) {
        note[thirteenth_note] = place == THIRTEENTH ? 0 : 'n';
        note[NOTE_BYTES] = 0;
        export_note(settle(BOOKS_MEMBER_LINE, line, BOOKS_REASON_OTHER, CENTS), note);
    }
    return strrchr(export_row(world_part(BOOKS_PART_BANK_LINES, 0), 1), ';') + 1;
}

static void t_an_explanation_without_room_counts_the_rest(ctest_t *test) {
    const char *told = explanation_of(THIRTEENTH, LAST_NOTE_WITH_ROOM);
    CHECK_EQ_U64(test, strlen(told), VIEW_EXPORT_EXPLAINED_BYTES - 1u);
    CHECK(test, strstr(told, "more not shown") == NULL);
    told = explanation_of(THIRTEENTH, LAST_NOTE_WITH_ROOM + 1u);
    CHECK_EQ_U64(test, strlen(told), TWELVE_NOTES + strlen(" + 1 more not shown"));
    CHECK(test, strstr(told, "nnn + 1 more not shown") != NULL);
    told = explanation_of(THIRTEENTH + 1u, LAST_NOTE_WITH_ROOM);
    CHECK_EQ_U64(test, strlen(told), TWELVE_NOTES + strlen(" + 2 more not shown"));
    CHECK(test, strstr(told, "nnn + 2 more not shown") != NULL);
    told = explanation_of(MOST_MATCHES, NOTE_BYTES);
    CHECK_EQ_U64(test, strlen(told), TWELVE_NOTES + strlen(" + 243 more not shown"));
    CHECK(test, strstr(told, "nnn + 243 more not shown") != NULL);
}

CTEST_SUITE("view_export_many",
            {"an_expense_with_its_document_in_the_ninth_match_is_exported",
             t_an_expense_with_its_document_in_the_ninth_match_is_exported},
            {"every_matched_expense_is_a_line_or_in_the_total", t_every_matched_expense_is_a_line_or_in_the_total},
            {"a_bank_line_names_every_match_it_has", t_a_bank_line_names_every_match_it_has},
            {"a_fee_in_the_thirty_fourth_match_is_explained", t_a_fee_in_the_thirty_fourth_match_is_explained},
            {"an_invoice_finds_its_money_in_the_fifth_match",
             t_an_invoice_finds_its_money_in_the_fifth_match},
            {"an_own_transfer_in_the_fifth_match_is_a_pair", t_an_own_transfer_in_the_fifth_match_is_a_pair},
            {"a_statement_after_many_voided_ones_is_kept", t_a_statement_after_many_voided_ones_is_kept},
            {"every_statement_has_its_file_and_the_last_one_closes", t_every_statement_has_its_file_and_the_last_one_closes},
            {"an_explanation_without_room_counts_the_rest", t_an_explanation_without_room_counts_the_rest})
