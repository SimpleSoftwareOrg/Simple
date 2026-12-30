#include "rt/require.h"
#include "systems/money/books/view_export/tests/view_export_fuzz_seed.h"

#include <string.h>

#include "lib/sim/testfit/testfit.h"
#include "systems/money/books/view_export/tests/view_export_bench.h"

enum { MONTHS = 5, NIGHTS = 8, NAMES = 6, BULK_LINES = 450, USD = 840 };

static const char *const months[MONTHS] = {"2026-10-01", "2026-11-01", "2026-11-01", "2026-12-01", "2026-11-01"};
static const char *const nights[NIGHTS] = {"2026-10-31", "2026-11-01", "2026-11-03", "2026-11-09", "2026-11-14",
                                           "2026-11-30", "2026-12-01", "2026-11-02"};
static const char *const names[NAMES] = {NULL, "", "Example Ltd", "Ice;Ltd", "Say \"hi\"", "line\nnext"};
static const char *const labels[] = {NULL, "", "main", "pay;old"};
static const char *const ibans[] = {NULL, "BG18XMPL91550123456789", "LT123500010001234567"};
static const char *const refs[] = {NULL, "5120001", "01000000-0000-0000-0000-0000000000c7"};
static const uint16_t currencies[] = {EXPORT_EUR, EXPORT_EUR, EXPORT_BGN, USD};
static const int64_t amounts[] = {5000, -5000, 100, -100, 0, 24580};

fuzz_cursor view_export_fuzz_start(const uint8_t *data, size_t size) {
    fuzz_cursor source = {.data = data, .size = size, .state = 14695981039346656037u};
    for (size_t place = 0; place < size; place++) source.state = (source.state ^ data[place]) * 1099511628211u;
    return source;
}

uint8_t view_export_fuzz_byte(fuzz_cursor *source) {
    if (source->index < source->size) return source->data[source->index++];
    source->state ^= source->state << 13;
    source->state ^= source->state >> 7;
    source->state ^= source->state << 17;
    return (source->state >> 24) & UINT8_MAX;
}

uint32_t fuzz_pick(fuzz_cursor *source, size_t count) {
    return view_export_fuzz_byte(source) % count;
}

int64_t fuzz_modest(fuzz_cursor *source) {
    uint32_t value = (uint32_t)view_export_fuzz_byte(source) | (uint32_t)view_export_fuzz_byte(source) << 8 | (uint32_t)view_export_fuzz_byte(source) << 16;
    if (fuzz_pick(source, 3) == 0u) return amounts[fuzz_pick(source, sizeof amounts / sizeof amounts[0])];
    return (int64_t)(value % 2000001u) - 1000000;
}

const char *fuzz_month(fuzz_cursor *source) {
    return months[fuzz_pick(source, MONTHS)];
}

const char *fuzz_night(fuzz_cursor *source) {
    return nights[fuzz_pick(source, NIGHTS)];
}

const char *view_export_fuzz_name(fuzz_cursor *source) {
    return names[fuzz_pick(source, NAMES)];
}

static void seed_accounts(fuzz_cursor *source) {
    uint32_t total = fuzz_pick(source, 4);
    for (uint32_t place = 0; place < total; place++) {
        uint8_t account = export_account(labels[fuzz_pick(source, 4)], currencies[fuzz_pick(source, 4)], ibans[fuzz_pick(source, 3)]);
        books_bankbook_account_set *held = &export_book()->accounts[account - 1u];
        if (fuzz_pick(source, 6) == 0u) held->opened_day = export_day("2026-11-20");
        if (fuzz_pick(source, 6) == 0u) held->closed_day = export_day("2026-10-15");
    }
}

static void seed_statements(fuzz_cursor *source) {
    static const char *const ends[] = {"2026-10-31", "2026-11-15", "2026-11-30", "2026-12-31", "2026-11-30"};
    uint32_t total = fuzz_pick(source, 6);
    for (uint32_t place = 0; place < total; place++) {
        uint16_t statement = export_statement(testfit_u8(1u + fuzz_pick(source, 3)), ends[fuzz_pick(source, 5)], fuzz_modest(source),
                                              fuzz_pick(source, 3) == 0u ? 0u : 1u + fuzz_pick(source, 6));
        books_bankbook_statement_set *held = &export_book()->statements[statement - 1u];
        if (fuzz_pick(source, 3) == 0u) held->source_file = 1u + fuzz_pick(source, 8);
        if (fuzz_pick(source, 8) == 0u) held->void_reason = 1;
    }
}

static void seed_many_statements(fuzz_cursor *source) {
    static const char *const ends[] = {"2026-11-15", "2026-11-30", "2026-12-31"};
    uint32_t total = 60u + fuzz_pick(source, 60);
    for (uint32_t place = 0; place < total; place++) {
        uint16_t statement = export_statement(1, ends[fuzz_pick(source, 3)], fuzz_modest(source), 1u + fuzz_pick(source, 6));
        books_bankbook_statement_set *held = &export_book()->statements[statement - 1u];
        held->from_day += (int32_t)fuzz_pick(source, 12);
        held->void_reason = fuzz_pick(source, 4) == 0u ? 0u : 1u;
    }
}

static void seed_line(fuzz_cursor *source, const char *booked) {
    export_line_seed seed = {.account = testfit_u8(1u + fuzz_pick(source, 3)), .kind = testfit_u8(fuzz_pick(source, 16)),
                             .rows = testfit_u16(fuzz_pick(source, 3)), .booked = booked, .amount_cents = fuzz_modest(source),
                             .balance_cents = fuzz_pick(source, 2) == 0u ? BANKBOOK_NO_BALANCE : fuzz_modest(source),
                             .name = view_export_fuzz_name(source), .party = view_export_fuzz_name(source), .reference = view_export_fuzz_name(source),
                             .ref = refs[fuzz_pick(source, 3)]};
    uint32_t line;
    if (fuzz_pick(source, 4) == 0u) seed.value = fuzz_night(source);
    line = export_line(&seed);
    if (fuzz_pick(source, 10) == 0u) export_book()->lines[line - 1u].line.void_reason = 1;
    if (fuzz_pick(source, 2) == 0u) export_allocate(line, fuzz_pick(source, 4) == 0u ? 1 : seed.amount_cents);
    if (fuzz_pick(source, 8) == 0u) export_matches()->line_unbalanced[line - 1u] = 1;
}

static void seed_lines(fuzz_cursor *source) {
    uint32_t total = fuzz_pick(source, 10);
    if (fuzz_pick(source, 24) == 0u) total = BULK_LINES;
    for (uint32_t place = 0; place < total; place++) seed_line(source, fuzz_night(source));
}

static void seed_invoice(fuzz_cursor *source) {
    static const char *const paths[] = {NULL, "scans/a.PDF", "scans/b", "x.tar.gz", "dir.v/file", "a.toolongext1", "c.p-f"};
    static const char *const numbers[] = {"F-142", "F/12 3", "", "a\"b;c"};
    static const char *const eiks[] = {"204000028", "175000011", "", "2040000280001"};
    export_invoice_seed seed = {.issued = fuzz_pick(source, 6) == 0u ? NULL : fuzz_night(source), .due = fuzz_night(source),
                                .eik = eiks[fuzz_pick(source, 4)], .number = numbers[fuzz_pick(source, 4)],
                                .supplier = view_export_fuzz_name(source), .vat_no = view_export_fuzz_name(source), .path = paths[fuzz_pick(source, 7)],
                                .drive_id = view_export_fuzz_name(source), .net_cents = testfit_signed_i32(fuzz_modest(source)),
                                .vat_cents = testfit_signed_i32(fuzz_modest(source)), .gross_cents = testfit_signed_i32(fuzz_modest(source)),
                                .currency = currencies[fuzz_pick(source, 4)], .kind = testfit_u8(fuzz_pick(source, 6)),
                                .mime = testfit_u8(fuzz_pick(source, 8)), .paid_by = testfit_u8(fuzz_pick(source, 5)),
                                .paid_ref = fuzz_pick(source, 9)};
    uint32_t invoice;
    if (fuzz_pick(source, 3) == 0u) seed.tax = fuzz_night(source);
    invoice = export_invoice(&seed);
    if (fuzz_pick(source, 8) == 0u) export_invoices()->records[invoice - 1u].verdict = 0;
}

static void seed_ledger(fuzz_cursor *source) {
    uint32_t total = fuzz_pick(source, 8);
    for (uint32_t place = 0; place < total; place++) {
        export_entry_seed seed = {.night = fuzz_night(source), .direction = testfit_u8(1u + fuzz_pick(source, 2)),
                                  .kind = testfit_u8(fuzz_pick(source, 8)), .category = testfit_u8(fuzz_pick(source, 12)),
                                  .amount_cents = testfit_signed_i32(fuzz_modest(source)), .counterparty = view_export_fuzz_name(source)};
        if (fuzz_pick(source, 8) == 0u) seed.flags = LEDGER_SHARED_FLAG_VOIDED;
        rigor_require(export_entry(&seed) != 0u);
    }
    total = fuzz_pick(source, 4);
    for (uint32_t place = 0; place < total; place++) {
        rigor_require(export_count(fuzz_night(source), testfit_signed_i32(fuzz_modest(source)), fuzz_modest(source)) != 0u);
    }
}

void fuzz_seed_money(fuzz_cursor *source) {
    uint32_t total = fuzz_pick(source, 9);
    seed_accounts(source);
    for (uint32_t place = 0; place < total; place++) seed_invoice(source);
    seed_statements(source);
    if (fuzz_pick(source, 12) == 0u) seed_many_statements(source);
    seed_lines(source);
    seed_ledger(source);
}

void view_export_fuzz_seed_world(fuzz_cursor *source) {
    export_person(EXPORT_PERSON, "Ana Petrova");
    fuzz_seed_money(source);
    view_export_fuzz_seed_matches(source);
    fuzz_seed_fiscal(source);
    fuzz_seed_months(source);
}
