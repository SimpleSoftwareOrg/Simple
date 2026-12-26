#include "lib/base/core/parse.h"
#include "lib/fmt/reldecl/src/reldecl_internal.h"

enum { HUNDRED = 100, TEN = 10, FRACTION_DIGITS = 2 };

bool reldecl_take_whole(core_str_t text, uint64_t most, uint64_t *value) {
    if (text.len > 1u && text.ptr[0] == '0') return false;
    return core_parse_u64(text, value) && *value <= most;
}

static bool hundredths_of(core_str_t text, uint64_t *value) {
    core_str_t part;
    core_str_t fraction;
    uint64_t whole = 0;
    uint64_t parts = 0;
    bool dot = core_str_split_once(text, core_str_from_cstr("."), &part, &fraction);
    if (!reldecl_take_whole(part, RELDECL_PARTS_MOST / HUNDRED, &whole)) return false;
    if (dot && (fraction.len != FRACTION_DIGITS || !core_parse_u64(fraction, &parts))) return false;
    *value = whole * HUNDRED + parts;
    return *value <= RELDECL_PARTS_MOST;
}

bool reldecl_take_number(core_str_t text, reldecl_number *number) {
    bool less = core_str_starts_with(text, core_str_from_cstr("-"));
    core_str_t digits = text;
    uint64_t size = 0;
    number->sign = less || core_str_starts_with(text, core_str_from_cstr("+"));
    if (number->sign) digits = (core_str_t){text.ptr + 1, text.len - 1u};
    number->share = digits.len > 0 && digits.ptr[digits.len - 1u] == '%';
    if (number->share) digits.len--;
    if (!(number->share ? hundredths_of(digits, &size) : reldecl_take_whole(digits, INT64_MAX, &size))) return false;
    number->value = less ? -(int64_t)size : (int64_t)size;
    return true;
}

static void put_share(core_buf_t *into, uint64_t size) {
    uint64_t parts = size % HUNDRED;
    core_buf_put_u64(into, size / HUNDRED);
    if (parts != 0) {
        core_buf_put_char(into, '.');
        core_buf_put_u64(into, parts / TEN);
        core_buf_put_u64(into, parts % TEN);
    }
    core_buf_put_char(into, '%');
}

void reldecl_put_number(core_buf_t *into, reldecl_number number) {
    uint64_t size = number.value < 0 ? 0u - (uint64_t)number.value : (uint64_t)number.value;
    if (number.value < 0) core_buf_put_char(into, '-');
    else if (number.sign) core_buf_put_char(into, '+');
    if (number.share) put_share(into, size);
    else core_buf_put_u64(into, size);
}
