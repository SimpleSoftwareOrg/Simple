#include "lib/fmt/jnum/jnum.h"

#include "lib/base/core/parse.h"

static bool digit_at(const unsigned char *s, size_t n, size_t pos) { return pos < n && s[pos] >= '0' && s[pos] <= '9'; }

static size_t skip_digits(const unsigned char *s, size_t n, size_t pos) {
    while (digit_at(s, n, pos)) {
        pos++;
    }
    return pos;
}

static bool scan_int(jnum_span_t span, size_t *pos) {
    size_t i = *pos;
    if (span.s[i] == '-') {
        i++;
    }
    if (!digit_at(span.s, span.n, i)) {
        *pos = i;
        return false;
    }
    if (span.s[i] == '0') {
        i++;
        *pos = i;
        return !digit_at(span.s, span.n, i);
    }
    *pos = skip_digits(span.s, span.n, i);
    return true;
}

static bool scan_frac(jnum_span_t span, size_t *pos) {
    size_t i = *pos;
    if (i >= span.n || span.s[i] != '.') {
        return true;
    }
    i++;
    if (!digit_at(span.s, span.n, i)) {
        *pos = i;
        return false;
    }
    *pos = skip_digits(span.s, span.n, i);
    return true;
}

static bool scan_exp(jnum_span_t span, size_t *pos) {
    size_t i = *pos;
    if (i >= span.n || (span.s[i] != 'e' && span.s[i] != 'E')) {
        return true;
    }
    i++;
    if (i < span.n && (span.s[i] == '+' || span.s[i] == '-')) {
        i++;
    }
    if (!digit_at(span.s, span.n, i)) {
        *pos = i;
        return false;
    }
    *pos = skip_digits(span.s, span.n, i);
    return true;
}

bool jnum_scan(jnum_span_t span, size_t start, jnum_out_t *out) {
    size_t pos = start;
    if (!scan_int(span, &pos) || !scan_frac(span, &pos) || !scan_exp(span, &pos)) {
        out->err = pos;
        return false;
    }
    out->end = pos;
    return true;
}

/* Splits a number's text into its sign and the rest. The text comes from jnum_scan, so it is -?digits... and
 * never empty. core_parse_u64 then accepts only a pure digit string, which rejects a fraction or an exponent. */
static void split_sign(core_str_t t, bool *neg, core_str_t *digits) {
    *neg = t.ptr[0] == '-';
    digits->ptr = t.ptr + *neg;
    digits->len = t.len - *neg;
}

bool jnum_to_u64(core_str_t text, uint64_t *out) {
    core_str_t d;
    bool neg;
    uint64_t mag;
    split_sign(text, &neg, &d);
    if (neg || !core_parse_u64(d, &mag)) {
        return false;
    }
    *out = mag;
    return true;
}

bool jnum_to_i64(core_str_t text, int64_t *out) {
    core_str_t d;
    bool neg;
    uint64_t mag;
    uint64_t limit;
    split_sign(text, &neg, &d);
    if (!core_parse_u64(d, &mag)) {
        return false;
    }
    limit = neg ? (uint64_t)INT64_MAX + 1u : (uint64_t)INT64_MAX;
    if (mag > limit) {
        return false;
    }
    *out = neg ? (int64_t)(0u - mag) : (int64_t)mag;
    return true;
}
