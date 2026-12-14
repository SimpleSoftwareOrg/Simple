#include "systems/outside/icash/icash_lines/src/icash_lines_part.h"

enum { WHOLE_DIGITS_MAX = 12, FRACTION_DIGITS_MAX = 6, DECIMAL_BASE = 10 };

static const uint64_t fraction_scale[FRACTION_DIGITS_MAX + 1] = {1000000, 100000, 10000, 1000, 100, 10, 1};
static const uint64_t micro_per_whole = 1000000;
static const uint64_t micro_high_split = 10000;
static const uint64_t product_per_cent = 10000000000;
static const uint64_t quantity_micro_most = 2000000000;
static const uint64_t price_micro_most = 2000000000000;

static const char decimal_digits[] = "0123456789";

uint8_t icash_lines_digit(char byte) {
    for (uint8_t value = 0; value < DECIMAL_BASE; value++) {
        if (decimal_digits[value] == byte) return value;
    }
    return DECIMAL_BASE;
}

static size_t digits_at(core_str_t text, size_t position) {
    size_t end = position;
    while (end < text.len && icash_lines_digit(text.ptr[end]) < DECIMAL_BASE) end++;
    return end - position;
}

static uint64_t digits_value(const char *text, size_t count) {
    uint64_t value = 0;
    for (size_t place = 0; place < count; place++) value = value * DECIMAL_BASE + icash_lines_digit(text[place]);
    return value;
}

bool icash_lines_text_is(core_str_t text, const char *literal) {
    return core_str_eq(text, core_str_from_cstr(literal));
}

bool icash_lines_to_i32(int64_t value, int32_t *out) {
    uint64_t magnitude = value < 0 ? 0u - (uint64_t)value : (uint64_t)value;
    int32_t built = 0;
    if (magnitude > INT32_MAX) return false;
    for (int32_t bit = 30; bit >= 0; bit--) built = built * 2 + (((magnitude >> bit) & 1u) != 0 ? 1 : 0);
    *out = value < 0 ? -built : built;
    return true;
}

static bool fraction_at(core_str_t text, size_t dot, size_t *fraction) {
    if (text.ptr[dot] != '.') return false;
    *fraction = digits_at(text, dot + 1);
    return *fraction > 0 && *fraction <= FRACTION_DIGITS_MAX && dot + 1 + *fraction == text.len;
}

bool icash_lines_micro(core_str_t text, int64_t *micro) {
    size_t start = 0, whole, fraction = 0;
    uint64_t magnitude;
    if (text.ptr == NULL || text.len == 0) return false;
    if (text.ptr[0] == '-') start = 1;
    whole = digits_at(text, start);
    if (whole == 0 || whole > WHOLE_DIGITS_MAX) return false;
    if (start + whole < text.len && !fraction_at(text, start + whole, &fraction)) return false;
    magnitude = digits_value(text.ptr + start, whole) * micro_per_whole;
    if (fraction > 0) magnitude += digits_value(text.ptr + start + whole + 1, fraction) * fraction_scale[fraction];
    *micro = start == 1 ? -(int64_t)magnitude : (int64_t)magnitude;
    return true;
}

static uint64_t magnitude_of(int64_t value) {
    return value < 0 ? 0u - (uint64_t)value : (uint64_t)value;
}

int64_t icash_lines_round(int64_t micro, int64_t micro_per_unit) {
    uint64_t magnitude = magnitude_of(micro);
    uint64_t per = magnitude_of(micro_per_unit);
    uint64_t units;
    if (per == 0) return 0;
    units = magnitude / per;
    if ((magnitude % per) * 2u >= per) units++;
    return micro < 0 ? -(int64_t)units : (int64_t)units;
}

bool icash_lines_product_cents(int64_t quantity_micro, int64_t price_micro, int64_t *cents) {
    uint64_t quantity = magnitude_of(quantity_micro), price = magnitude_of(price_micro);
    uint64_t high, rest, units;
    if (quantity > quantity_micro_most || price > price_micro_most) return false;
    high = quantity * (price / micro_per_whole);
    rest = (high % micro_high_split) * micro_per_whole + quantity * (price % micro_per_whole);
    units = high / micro_high_split + rest / product_per_cent;
    if ((rest % product_per_cent) * 2u >= product_per_cent) units++;
    *cents = (quantity_micro < 0) != (price_micro < 0) ? -(int64_t)units : (int64_t)units;
    return true;
}

uint8_t icash_lines_status_of(core_str_t text) {
    if (icash_lines_text_is(text, "NORMAL")) return ICASH_LINES_STATUS_NORMAL;
    if (icash_lines_text_is(text, "DELETED")) return ICASH_LINES_STATUS_DELETED;
    if (icash_lines_text_is(text, "POS_OPEN")) return ICASH_LINES_STATUS_POS_OPEN;
    if (icash_lines_text_is(text, "TEMP")) return ICASH_LINES_STATUS_TEMP;
    return ICASH_LINES_STATUS_OTHER;
}

uint8_t icash_lines_kind_of(core_str_t text) {
    if (icash_lines_text_is(text, "Sell")) return ICASH_LINES_KIND_SALE;
    if (icash_lines_text_is(text, "ReturnClient")) return ICASH_LINES_KIND_REFUND;
    return ICASH_LINES_KIND_OTHER;
}
