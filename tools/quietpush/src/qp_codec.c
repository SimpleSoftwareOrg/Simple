#include "tools/quietpush/quietpush.h"
#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "lib/base/core/parse.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/fmt/jutf8/jutf8.h"
#include "lib/fmt/jw/jw.h"
enum { QP_SEC_PER_DAY = 86400, QP_SEQ_TAG = 0x30, QP_INT_TAG = 0x02, QP_SHORT_MAX = 0x7f, QP_LEN_ONE = 0x81, QP_LEN_TWO = 0x82 };
static const char qp_b64_chars[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
bool qp_utf8_valid(core_str_t text) {
    size_t pos = 0;
    const unsigned char *bytes = (const unsigned char *)text.ptr;
    while (pos < text.len) {
        size_t step = json_utf8_seq_len(bytes + pos, text.len - pos);
        if (step == 0 || bytes[pos] == 0) return false;
        pos += step;
    }
    return true;
}
size_t qp_b64url_encode(core_str_t src, core_buf_t *out) {
    size_t pos = 0, start = core_buf_len(out);
    const unsigned char *bytes = (const unsigned char *)src.ptr;
    while (pos < src.len) {
        uint32_t acc = (uint32_t)bytes[pos] << 16;
        if (pos + 1 < src.len) acc |= (uint32_t)bytes[pos + 1] << 8;
        if (pos + 2 < src.len) acc |= (uint32_t)bytes[pos + 2];
        core_buf_put_char(out, qp_b64_chars[(acc >> 18) & 0x3f]);
        core_buf_put_char(out, qp_b64_chars[(acc >> 12) & 0x3f]);
        if (pos + 1 < src.len) core_buf_put_char(out, qp_b64_chars[(acc >> 6) & 0x3f]);
        if (pos + 2 < src.len) core_buf_put_char(out, qp_b64_chars[acc & 0x3f]);
        pos += 3;
    }
    return core_buf_overflow(out) ? 0 : core_buf_len(out) - start;
}
static bool der_read_len(const uint8_t *buf, size_t limit, size_t *pos, size_t *len) {
    if (*pos >= limit) return false;
    uint8_t first = buf[*pos];
    *pos += 1;
    if (first <= QP_SHORT_MAX) { *len = first; return *len <= limit - *pos; }
    if (first == QP_LEN_ONE && *pos < limit) { *len = buf[*pos]; *pos += 1; return *len > QP_SHORT_MAX && *len <= limit - *pos; }
    if (first == QP_LEN_TWO && limit - *pos >= 2) { *len = ((size_t)buf[*pos] << 8) | buf[*pos + 1]; *pos += 2; return *len > 255 && *len <= limit - *pos; }
    return false;
}
static bool der_read_half(const uint8_t *buf, size_t limit, size_t *pos, uint8_t half[QP_HALF_BYTES]) {
    size_t len = 0;
    if (*pos >= limit || buf[*pos] != QP_INT_TAG) return false;
    *pos += 1;
    if (!der_read_len(buf, limit, pos, &len) || len == 0) return false;
    size_t start = *pos; *pos += len;
    while (len > 0 && buf[start] == 0) { start += 1; len -= 1; }
    if (len > QP_HALF_BYTES) return false;
    memset(half, 0, QP_HALF_BYTES - len);
    if (len > 0) memcpy(half + (QP_HALF_BYTES - len), buf + start, len);
    return true;
}
bool qp_der_to_raw(core_str_t der, uint8_t raw[QP_SIG_BYTES]) {
    const uint8_t *bytes = (const uint8_t *)der.ptr;
    size_t pos = 1, seq_len = 0;
    if (der.ptr == NULL || der.len < 2 || bytes[0] != QP_SEQ_TAG) return false;
    if (!der_read_len(bytes, der.len, &pos, &seq_len) || pos + seq_len != der.len) return false;
    size_t seq_end = pos + seq_len;
    return der_read_half(bytes, seq_end, &pos, raw) && der_read_half(bytes, seq_end, &pos, raw + QP_HALF_BYTES) && pos == seq_end;
}
bool qp_parse_number(core_str_t text, int64_t *out) {
    core_str_t trimmed = core_str_trim(text);
    bool neg = false;
    uint64_t val = 0, cap = (uint64_t)INT64_MAX;
    if (trimmed.len == 0) return false;
    if (trimmed.ptr[0] == '-' || trimmed.ptr[0] == '+') { neg = trimmed.ptr[0] == '-'; trimmed.ptr += 1; trimmed.len -= 1; }
    if (neg) cap += 1;
    if (!core_parse_u64(trimmed, &val) || val > cap) return false;
    *out = neg ? (val == cap ? INT64_MIN : -(int64_t)val) : (int64_t)val;
    return true;
}
static bool float_bytes_ok(core_str_t text) {
    static const char allowed[] = "0123456789+-.eE";
    size_t pos;
    if (text.len == 0) return false;
    for (pos = 0; pos < text.len; pos += 1) { if (strchr(allowed, text.ptr[pos]) == NULL) return false; }
    return true;
}
bool qp_parse_float(core_str_t text, double *out) {
    core_str_t trimmed = core_str_trim(text);
    char copy[64], *end_ptr = NULL;
    if (trimmed.len >= sizeof copy || !float_bytes_ok(trimmed)) return false;
    memcpy(copy, trimmed.ptr, trimmed.len); copy[trimmed.len] = '\0';
    errno = 0; double val = strtod(copy, &end_ptr);
    if (end_ptr != copy + trimmed.len || errno == ERANGE || !isfinite(val)) return false;
    *out = val;
    return true;
}
bool qp_now_valid(double now_s) { return isfinite(now_s) && now_s >= -62135596800.0 && now_s <= 253402279199.0; }
void qp_format_stamp(int64_t sec, char out[QP_STAMP_BYTES]) {
    int64_t day = sec / QP_SEC_PER_DAY, rem = sec % QP_SEC_PER_DAY;
    if (rem < 0) { rem += QP_SEC_PER_DAY; day -= 1; }
    eutime_date date = eutime_date_of_day((int32_t)day);
    int32_t len = snprintf(out, QP_STAMP_BYTES, "%04d-%02d-%02dT%02d:%02d:%02dZ", date.year, date.month, date.day,
                           (int32_t)(rem / 3600), (int32_t)((rem / 60) % 60), (int32_t)(rem % 60));
    if (len != QP_STAMP_BYTES - 1) out[0] = '\0';
}
bool qp_build_claims(core_str_t origin, core_str_t contact, int64_t exp_s, core_buf_t *out) {
    json_writer_t writer;
    if (!json_w_init(&writer, out)) return false;
    json_w_begin_object(&writer);
    json_w_key(&writer, core_str_from_cstr("aud")); json_w_string(&writer, origin);
    json_w_key(&writer, core_str_from_cstr("exp")); json_w_i64(&writer, exp_s);
    json_w_key(&writer, core_str_from_cstr("sub")); json_w_string(&writer, contact);
    json_w_end_object(&writer);
    return json_w_done(&writer);
}
static bool append_escaped(core_buf_t *out, core_str_t val) {
    size_t pos;
    for (pos = 0; pos < val.len; pos += 1) {
        unsigned char byte = (unsigned char)val.ptr[pos];
        if (core_ascii_control(byte)) return false;
        if (byte == '"' || byte == '\\') core_buf_put_char(out, '\\');
        core_buf_put_char(out, val.ptr[pos]);
    }
    return !core_buf_overflow(out);
}
bool qp_build_curl_cfg(const qp_url *url, core_str_t auth_val, core_buf_t *out) {
    core_buf_put_str(out, core_str_from_cstr("url = \"")); core_buf_put_str(out, url->scheme);
    core_buf_put_str(out, core_str_from_cstr("://")); core_buf_put_str(out, url->netloc);
    if (!append_escaped(out, url->target)) return false;
    core_buf_put_str(out, core_str_from_cstr("\"\nheader = \""));
    if (!append_escaped(out, auth_val)) return false;
    core_buf_put_str(out, core_str_from_cstr("\"\nheader = \"TTL: 3600\"\nheader = \"Urgency: high\"\nheader = \"Content-Length: 0\"\n"));
    return !core_buf_overflow(out);
}
