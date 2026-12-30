#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/base/core/parse.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/outside/viva/viva_text/viva_text.h"

enum {
    WHOLE_DIGITS_MAX = 13,
    FRACTION_DIGITS_MAX = 6,
    TIME_FRACTION_MAX = 7,
    U64_DIGITS_MAX = 20,
    MICRO_PER_CENT = 10000,
    CENTS_PER_WHOLE = 100,
    ZONE_BYTES = sizeof "+02:00" - 1
};

static const uint32_t micro_scale[FRACTION_DIGITS_MAX + 1] = {1000000, 100000, 10000, 1000, 100, 10, 1};

static bool is_digit(unsigned char byte) {
    return byte >= '0' && byte <= '9';
}

static size_t digits_at(core_str_t text, size_t position) {
    size_t end = position;
    while (end < text.len && is_digit((unsigned char)text.ptr[end])) end++;
    return end - position;
}

bool viva_text_digits_u64(core_str_t text, uint64_t *value) {
    return text.ptr != NULL && text.len <= U64_DIGITS_MAX && core_parse_u64(text, value);
}

static const uint64_t viva_text_round_factor = 2u;

static int64_t rounded_cents(bool negative, uint64_t whole, uint32_t micro) {
    uint64_t magnitude = whole * CENTS_PER_WHOLE + micro / MICRO_PER_CENT;
    if ((micro % MICRO_PER_CENT) * viva_text_round_factor >= MICRO_PER_CENT) magnitude++;
    return negative ? -(int64_t)magnitude : (int64_t)magnitude;
}

static bool fraction_micro(core_str_t number, size_t dot, uint32_t *micro) {
    uint32_t value = 0;
    uint64_t parsed = 0;
    size_t fraction;
    if (number.ptr[dot] != '.') return false;
    fraction = digits_at(number, dot + 1);
    if (fraction == 0 || fraction > FRACTION_DIGITS_MAX || dot + 1 + fraction != number.len) return false;
    if (!core_parse_u64((core_str_t){number.ptr + dot + 1, fraction}, &parsed) || !core_narrow_u32(parsed, &value)) return false;
    *micro = value * micro_scale[fraction];
    return true;
}

bool viva_text_cents(core_str_t number, int64_t *cents) {
    size_t position, whole;
    uint64_t units = 0;
    uint32_t micro = 0;
    if (number.ptr == NULL || number.len == 0) return false;
    position = number.ptr[0] == '-' ? 1 : 0;
    whole = digits_at(number, position);
    if (whole == 0 || whole > WHOLE_DIGITS_MAX) return false;
    if (position + whole < number.len && !fraction_micro(number, position + whole, &micro)) return false;
    if (!core_parse_u64((core_str_t){number.ptr + position, whole}, &units)) return false;
    *cents = rounded_cents(position == 1, units, micro);
    return true;
}

static size_t fraction_end(core_str_t text, size_t position) {
    size_t count;
    if (position >= text.len || text.ptr[position] != '.') return position;
    count = digits_at(text, position + 1);
    if (count == 0 || count > TIME_FRACTION_MAX) return 0;
    return position + 1 + count;
}

bool viva_text_time_utc(core_str_t text, int64_t *utc) {
    char plain[EUTIME_STAMP_TEXT_BYTES + ZONE_BYTES];
    size_t zone_at, zone_bytes;
    int64_t value;
    if (text.ptr == NULL || text.len < EUTIME_STAMP_TEXT_BYTES + 1) return false;
    zone_at = fraction_end(text, EUTIME_STAMP_TEXT_BYTES);
    zone_bytes = text.len - zone_at;
    if (zone_at == 0 || (zone_bytes != 1 && zone_bytes != ZONE_BYTES)) return false;
    memcpy(plain, text.ptr, EUTIME_STAMP_TEXT_BYTES);
    memcpy(plain + EUTIME_STAMP_TEXT_BYTES, text.ptr + zone_at, zone_bytes);
    if (!eutime_utc_read((core_str_t){plain, EUTIME_STAMP_TEXT_BYTES + zone_bytes}, &value) || value <= 0) return false;
    *utc = value;
    return true;
}
