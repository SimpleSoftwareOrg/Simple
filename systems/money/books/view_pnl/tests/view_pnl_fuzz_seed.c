#include "rt/require.h"
#include "systems/money/books/view_pnl/tests/view_pnl_fuzz_seed.h"

#include <string.h>

#include "lib/sim/testfit/testfit.h"
#include "systems/money/books/view_pnl/tests/view_pnl_bench.h"

enum { MONTHS = 4, EIKS = 8, NIGHTS = 5 };

static const int64_t extremes[] = {0, 1, -1, 100, -100, 123456, -123456, INT64_MAX, INT64_MIN, INT64_MIN + 1};
static const char *const months[MONTHS] = {"2026-10-01", "2026-11-01", "2026-12-01", "2026-11-01"};
static const char *const nights[NIGHTS] = {"2026-10-31", "2026-11-01", "2026-11-14", "2026-11-30", "2026-12-01"};
static const char *const eiks[EIKS] = {"204000028", "204000035", "204000010", "2040000280001", "204000042", "204000074",
                                       "204000050", ""};
static const char *const names[] = {NULL, "Example Ltd", "Other Co", "Ice;Ltd"};
static const uint16_t currencies[] = {VP_EUR, VP_EUR, VP_EUR, VP_BGN, VP_USD};
static const uint8_t reasons[] = {BOOKS_REASON_FEE, BOOKS_REASON_SALARY, BOOKS_REASON_CONTRIBUTIONS, BOOKS_REASON_OTHER_TAX,
                                  BOOKS_REASON_VAT, BOOKS_REASON_UNDOCUMENTED, BOOKS_REASON_UNDOCUMENTED};

fuzz_cursor view_pnl_fuzz_start(const uint8_t *data, size_t size) {
    fuzz_cursor source = {.data = data, .size = size, .state = 14695981039346656037u};
    for (size_t place = 0; place < size; place++) source.state = (source.state ^ data[place]) * 1099511628211u;
    return source;
}

uint8_t view_pnl_fuzz_byte(fuzz_cursor *source) {
    if (source->index < source->size) return source->data[source->index++];
    source->state ^= source->state << 13;
    source->state ^= source->state >> 7;
    source->state ^= source->state << 17;
    return (source->state >> 24) & UINT8_MAX;
}

uint32_t view_pnl_fuzz_pick(fuzz_cursor *source, size_t count) {
    return view_pnl_fuzz_byte(source) % count;
}

uint32_t view_pnl_fuzz_word(fuzz_cursor *source) {
    uint32_t value = 0;
    for (int shift = 0; shift < 32; shift += 8) value |= (uint32_t)view_pnl_fuzz_byte(source) << shift;
    return value;
}

int64_t view_pnl_fuzz_wide(fuzz_cursor *source) {
    if (view_pnl_fuzz_byte(source) % 3u == 0) return extremes[view_pnl_fuzz_pick(source, sizeof extremes / sizeof extremes[0])];
    return (int64_t)((uint64_t)view_pnl_fuzz_word(source) << 32 | view_pnl_fuzz_word(source)) % 100000000;
}

int64_t view_pnl_fuzz_modest(fuzz_cursor *source) {
    return view_pnl_fuzz_byte(source) % 8u == 0 ? view_pnl_fuzz_wide(source) : (int64_t)(view_pnl_fuzz_word(source) % 200001u) - 100000;
}

const char *view_pnl_fuzz_month(fuzz_cursor *source) {
    return months[view_pnl_fuzz_pick(source, MONTHS)];
}

const char *fuzz_eik(fuzz_cursor *source) {
    return eiks[view_pnl_fuzz_pick(source, EIKS)];
}

static void seed_invoices(fuzz_cursor *source) {
    uint32_t total = view_pnl_fuzz_pick(source, 14);
    for (uint32_t place = 0; place < total; place++) {
        vp_invoice_seed seed = {.kind = testfit_u8(view_pnl_fuzz_pick(source, 12) == 0u ? INVOICES_KIND_PROFORMA : 1u + view_pnl_fuzz_pick(source, 3)),
                                .currency = currencies[view_pnl_fuzz_pick(source, 5)], .net_cents = view_pnl_fuzz_modest(source) % 90000,
                                .gross_cents = view_pnl_fuzz_modest(source) % 90000,
                                .tax_day = view_pnl_fuzz_pick(source, 3) == 0u ? nights[view_pnl_fuzz_pick(source, NIGHTS)] : NULL,
                                .issued_day = view_pnl_fuzz_pick(source, 8) == 0u ? NULL : nights[view_pnl_fuzz_pick(source, NIGHTS)],
                                .eik = fuzz_eik(source), .supplier = names[view_pnl_fuzz_pick(source, 4)]};
        rigor_require(vp_invoice(&seed) != 0u);
    }
}

static void seed_classes(fuzz_cursor *source) {
    for (uint32_t place = 0; place < EIKS - 1u; place++) {
        if (view_pnl_fuzz_pick(source, 3) == 0u) rigor_require(vp_class(eiks[place], testfit_u8(view_pnl_fuzz_pick(source, 10))));
    }
}

static void seed_stored_class(fuzz_cursor *source) {
    monthend_months *held = vp_months();
    const char *eik = eiks[view_pnl_fuzz_pick(source, EIKS - 1u)];
    if (view_pnl_fuzz_pick(source, 16) != 0u || held->n_classes >= MONTHEND_CLASSES) return;
    memcpy(held->classes[held->n_classes].eik, eik, strlen(eik));
    held->classes[held->n_classes].supplier_class = testfit_u8(10u + view_pnl_fuzz_pick(source, 200));
    held->n_classes++;
}

static void seed_closes(fuzz_cursor *source) {
    for (uint32_t place = 0; place < MONTHS - 1u; place++) {
        int64_t decided_s;
        bool with_figures;
        bool month_ok = place < 2u;
        bool closed;
        if (view_pnl_fuzz_pick(source, 3) != 0u) continue;
        decided_s = 1793966400 + (int64_t)view_pnl_fuzz_pick(source, 20) * 86400;
        with_figures = view_pnl_fuzz_pick(source, 2) == 0u;
        closed = vp_close(months[place], decided_s, with_figures);
        rigor_require(with_figures ? (!closed || month_ok) : (closed == month_ok));
    }
}

static void seed_money(fuzz_cursor *source) {
    uint32_t total = view_pnl_fuzz_pick(source, 14);
    for (uint32_t place = 0; place < total; place++) {
        uint32_t which = view_pnl_fuzz_pick(source, 8);
        if (which == 7u) {
            rigor_require(vp_invoice_member(view_pnl_fuzz_month(source), 1u + view_pnl_fuzz_pick(source, 16), view_pnl_fuzz_modest(source)) != 0u);
        } else {
            uint8_t reason = reasons[which];
            uint8_t kind = reason == BOOKS_REASON_UNDOCUMENTED ? testfit_u8(BOOKS_UNDOCUMENTED_SHIFT_PAY + view_pnl_fuzz_pick(source, 4)) : 0u;
            rigor_require(vp_reason(view_pnl_fuzz_month(source), reason, kind, view_pnl_fuzz_modest(source)) != 0u);
        }
    }
    for (uint32_t place = 0; place < vp_matches()->n_matches; place++) {
        if (view_pnl_fuzz_pick(source, 6) == 0u) vp_matches()->matches[place].flags = testfit_u8(view_pnl_fuzz_pick(source, 8));
    }
}

static bool vp_report_amounts_fit(const int64_t amounts[BOOKS_AMOUNTS]) {
    for (size_t slot = 0; slot < BOOKS_AMOUNTS; slot++) {
        if (amounts[slot] > FISCAL_AMOUNT_MAX_CENTS || amounts[slot] < -FISCAL_AMOUNT_MAX_CENTS) return false;
    }
    return true;
}

static void seed_reports(fuzz_cursor *source, uint8_t device) {
    for (uint32_t place = 0; place < 4u; place++) {
        int64_t amounts[BOOKS_AMOUNTS];
        vp_report_seed seed = {.device = device, .kind = 1u + place % 2u, .source = testfit_u8(1u + place / 2u),
                               .month = view_pnl_fuzz_month(source), .amounts = amounts};
        for (size_t slot = 0; slot < BOOKS_AMOUNTS; slot++) amounts[slot] = view_pnl_fuzz_modest(source);
        if (view_pnl_fuzz_pick(source, 3) != 0u) rigor_require(vp_report(&seed) == vp_report_amounts_fit(amounts));
    }
}

static void seed_fiscal(fuzz_cursor *source) {
    uint32_t total = view_pnl_fuzz_pick(source, 4);
    for (uint32_t place = 0; place < total; place++) {
        uint8_t device = vp_device(testfit_u8(1u + view_pnl_fuzz_pick(source, 3)), view_pnl_fuzz_pick(source, 2) == 0u ? BOOKS_MIRROR_POS : BOOKS_MIRROR_NONE,
                                   view_pnl_fuzz_pick(source, 4) == 0u ? "2026-11-20" : "2025-06-01");
        if (device != 0u) seed_reports(source, device);
    }
}

static void seed_receipt(fuzz_cursor *source) {
    const char *night = nights[view_pnl_fuzz_pick(source, NIGHTS)];
    uint8_t reg = testfit_u8(1u + view_pnl_fuzz_pick(source, 3));
    int32_t cash = testfit_signed_i32(view_pnl_fuzz_modest(source) % 90000);
    int32_t card = testfit_signed_i32(view_pnl_fuzz_modest(source) % 90000);
    rigor_require(vp_receipt(night, reg, cash, card) == (cash >= 0 && card >= 0));
}

static void seed_nights(fuzz_cursor *source) {
    uint32_t total = view_pnl_fuzz_pick(source, 4);
    for (uint32_t place = 0; place < total; place++) {
        seed_receipt(source);
        if (view_pnl_fuzz_pick(source, 2) == 0u) rigor_require(vp_shift(nights[view_pnl_fuzz_pick(source, NIGHTS)], 41,
                view_pnl_fuzz_modest(source) % 90000));
        if (view_pnl_fuzz_pick(source, 2) == 0u) rigor_require(vp_bank_night(nights[view_pnl_fuzz_pick(source, NIGHTS)], view_pnl_fuzz_modest(source),
                view_pnl_fuzz_modest(source)));
    }
}

void view_pnl_fuzz_seed_world(fuzz_cursor *source) {
    seed_invoices(source);
    seed_classes(source);
    seed_stored_class(source);
    seed_money(source);
    seed_fiscal(source);
    seed_nights(source);
    seed_closes(source);
}
