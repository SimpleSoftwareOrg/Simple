#include "lib/fmt/euro/euro.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/sim/testfit/testfit.h"
#include "lib/view/words/words.h"
#include "systems/money/books/view_export/tests/view_export_model.h"

static void put_closing(model_text *out, const books_bankbook_statement_set *last, uint16_t currency) {
    int64_t euro = 0;
    if (last == NULL) {
        view_export_model_put(out, " | statements none | no closing\n");
        return;
    }
    view_export_model_put(out, " | closing ");
    view_export_model_put_cents(out, last->closing_cents);
    view_export_model_put(out, " ");
    model_put_str(out, words_currency_code(currency));
    if (currency != EURO_CURRENCY_EUR && !euro_from_cents(last->closing_cents, currency, &euro)) view_export_model_put(out, " (no euro value)");
    if (currency != EURO_CURRENCY_EUR && euro_from_cents(last->closing_cents, currency, &euro)) {
        view_export_model_put(out, " (");
        view_export_model_put_euro(out, euro);
        view_export_model_put(out, ")");
    }
    view_export_model_put(out, " on ");
    model_put_day(out, last->to_day);
    view_export_model_put(out, "\n");
}

static bool comes_after(const books_bankbook_statement_set *later, const books_bankbook_statement_set *earlier) {
    if (earlier == NULL) return true;
    return later->from_day > earlier->from_day || (later->from_day == earlier->from_day && later > earlier);
}

const books_bankbook_statement_set *model_statement_after(const model_state *state, const bankbook_range *range,
                                                          const books_bankbook_statement_set *previous) {
    const books_bankbook_statement_set *next = NULL;
    for (uint32_t place = 0; place < state->book->n_statements; place++) {
        const books_bankbook_statement_set *held = &state->book->statements[place];
        if (held->account != range->account || held->from_day > range->to_day || held->to_day < range->from_day) continue;
        if (comes_after(held, previous) && (next == NULL || comes_after(next, held))) next = held;
    }
    return next;
}

static void put_statements(model_text *out, const model_state *state, const bankbook_range *range, uint16_t currency) {
    const books_bankbook_statement_set *held;
    const books_bankbook_statement_set *last = NULL;
    for (held = model_statement_after(state, range, NULL); held != NULL; held = model_statement_after(state, range, held)) {
        if (held->void_reason != 0u) continue;
        view_export_model_put(out, last == NULL ? " | statements " : ", ");
        model_put_number(out, held->statement);
        if (last == NULL || held->to_day >= last->to_day) last = held;
    }
    put_closing(out, last, currency);
}

static void put_account_line(model_text *out, const model_state *state, const bankbook_range *range) {
    const books_bankbook_account_set *account = bankbook_account(state->book, range->account);
    view_export_model_put(out, "Account ");
    model_put_number(out, range->account);
    view_export_model_put(out, " ");
    model_put_account(out, state, range->account);
    view_export_model_put(out, " | ");
    model_put_str(out, words_currency_code(account->currency));
    view_export_model_put(out, " | IBAN ");
    if (account->iban_len == 0u) view_export_model_put(out, "none");
    if (account->iban_len < BOOKS_IBAN_MAX) model_put_str(out, (core_str_t){account->iban, account->iban_len});
    put_statements(out, state, range, account->currency);
}

void view_export_model_accounts(model_text *out, const model_state *state, int32_t month) {
    bankbook_range range = {.from_day = month, .to_day = eutime_month_next(month) - 1};
    for (uint32_t account = 1; bankbook_account(state->book, account) != NULL; account++) {
        range.account = testfit_u8(account);
        if (bankbook_active(state->book, &range)) put_account_line(out, state, &range);
    }
}

static void put_printed(model_text *out, const books_fiscal_report_set *report) {
    uint32_t to_check = (uint32_t)__builtin_popcount(report->review);
    view_export_model_put(out, "printed (");
    if (report->file == 0u) view_export_model_put(out, "journal");
    if (report->file != 0u) {
        view_export_model_put(out, "file ");
        model_put_number(out, report->file);
    }
    if ((report->flags & BOOKS_REPORT_CHECKED) != 0u) view_export_model_put(out, ", checked");
    if ((report->flags & BOOKS_REPORT_CHECKED) == 0u && to_check != 0u) {
        view_export_model_put(out, ", ");
        view_export_model_put_count(out, to_check, "figure to check", "figures to check");
    }
    view_export_model_put(out, ")");
}

static void put_report(model_text *out, const books_fiscal_report_set *report) {
    if (report->source != BOOKS_REPORT_ZSUM) put_printed(out, report);
    if (report->source == BOOKS_REPORT_ZSUM && report->z_count == 0u) view_export_model_put(out, "Z sum, no Z reports");
    if (report->source == BOOKS_REPORT_ZSUM && report->z_count != 0u) {
        view_export_model_put(out, "Z sum Z ");
        model_put_number(out, report->first_z);
        view_export_model_put(out, "-");
        model_put_number(out, report->last_z);
        view_export_model_put(out, " (");
        model_put_number(out, report->z_count);
        view_export_model_put(out, ")");
    }
    if (report->currency == EURO_CURRENCY_BGN) view_export_model_put(out, " in BGN");
}

static void put_held(model_text *out, const model_state *state, fiscal_key key) {
    const books_fiscal_report_set *found[4];
    size_t count = fiscal_reports_held(state->fiscal, &key, found, 4);
    view_export_model_put(out, model_kind_word(key.kind));
    view_export_model_put(out, " ");
    for (size_t index = 0; index < count; index++) {
        if (index > 0u) view_export_model_put(out, " and ");
        put_report(out, found[index]);
    }
    if (count == 0u) view_export_model_put(out, monthend_fiscal_waived(state->months, key.month_day, key.device, key.kind) ? "waived" : "missing");
}

static void put_device_line(model_text *out, const model_state *state, uint8_t device, int32_t month) {
    const books_fiscal_device_set *record = fiscal_device(state->fiscal, device);
    view_export_model_put(out, "Device ");
    model_put_number(out, device);
    view_export_model_put(out, " ");
    model_put_device(out, state, device);
    view_export_model_put(out, " | ");
    view_export_model_put(out, model_vendor_word(record->vendor));
    view_export_model_put(out, " | ");
    view_export_model_put(out, model_register_word(record->register_kind));
    view_export_model_put(out, record->mirror == BOOKS_MIRROR_POS ? " | pos " : " | not mirrored");
    if (record->mirror == BOOKS_MIRROR_POS) model_put_number(out, record->pos_register);
    view_export_model_put(out, " | ");
    put_held(out, state, (fiscal_key){.month_day = month, .device = device, .kind = BOOKS_REPORT_PAYMENTS});
    view_export_model_put(out, ", ");
    put_held(out, state, (fiscal_key){.month_day = month, .device = device, .kind = BOOKS_REPORT_VAT});
    view_export_model_put(out, "\n");
}

void model_devices(model_text *out, const model_state *state, int32_t month) {
    for (uint32_t device = 1; device <= UINT8_MAX && fiscal_device(state->fiscal, testfit_u8(device)) != NULL; device++) {
        if (fiscal_active(state->fiscal, testfit_u8(device), month)) put_device_line(out, state, testfit_u8(device), month);
    }
}
