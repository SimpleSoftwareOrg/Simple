#include <string.h>

#include "systems/posting/editorial/posting_lines/posting_lines.h"

static const char VIEW_HEX[16] = "0123456789abcdef";
static const char VIEW_DIGITS[10] = "0123456789";

void posting_view_buf_raw(posting_view_buf *buf, const char *text, size_t len) {
    if (len == 0 || text == NULL) return;
    if (buf->used >= buf->cap || len > buf->cap - buf->used) {
        buf->overflow = true;
        return;
    }
    memcpy(buf->data + buf->used, text, len);
    buf->used += len;
}

void posting_view_buf_cstr(posting_view_buf *buf, const char *text) {
    if (text != NULL) posting_view_buf_raw(buf, text, strlen(text));
}

void posting_view_buf_hex(posting_view_buf *buf, const uint8_t *bytes, size_t len) {
    char pair[2];
    for (size_t idx = 0; idx < len; idx++) {
        pair[0] = VIEW_HEX[(bytes[idx] >> 4) & 0x0Fu];
        pair[1] = VIEW_HEX[bytes[idx] & 0x0Fu];
        posting_view_buf_raw(buf, pair, 2u);
    }
}

void posting_view_buf_u64(posting_view_buf *buf, uint64_t value) {
    char tmp[20];
    size_t count = 0;
    if (value == 0) { posting_view_buf_raw(buf, "0", 1u); return; }
    while (value > 0 && count < sizeof tmp) {
        tmp[count] = VIEW_DIGITS[value % 10u];
        count += 1u;
        value /= 10u;
    }
    while (count > 0) {
        count -= 1u;
        posting_view_buf_raw(buf, &tmp[count], 1u);
    }
}

void posting_view_buf_i64(posting_view_buf *buf, int64_t value) {
    uint64_t mag;
    if (value < 0) {
        posting_view_buf_raw(buf, "-", 1u);
        mag = 0u - (uint64_t)value;
        posting_view_buf_u64(buf, mag);
        return;
    }
    posting_view_buf_u64(buf, (uint64_t)value);
}

void posting_view_buf_plain(posting_view_buf *buf, const char *text, size_t len) {
    for (size_t idx = 0; idx < len; idx++) {
        unsigned char byte = (unsigned char)text[idx];
        char out_ch = ' ';
        if (byte >= 0x20u && byte != 0x7Fu) out_ch = text[idx];
        posting_view_buf_raw(buf, &out_ch, 1u);
    }
}

void posting_view_buf_digits(posting_view_buf *buf, uint64_t value, uint32_t width) {
    char out[4];
    uint32_t used = width <= sizeof out ? width : 0u;
    for (uint32_t place = used; place > 0u; place--) {
        out[place - 1u] = VIEW_DIGITS[value % 10u];
        value /= 10u;
    }
    posting_view_buf_raw(buf, out, used);
}

void posting_view_buf_day(posting_view_buf *buf, int32_t year, uint8_t month, uint8_t day) {
    posting_view_buf_u64(buf, (uint64_t)year);
    posting_view_buf_raw(buf, "-", 1u);
    posting_view_buf_digits(buf, month, 2u);
    posting_view_buf_raw(buf, "-", 1u);
    posting_view_buf_digits(buf, day, 2u);
}

void posting_view_buf_clock(posting_view_buf *buf, uint8_t hour, uint8_t minute) {
    posting_view_buf_raw(buf, " ", 1u);
    posting_view_buf_digits(buf, hour, 2u);
    posting_view_buf_raw(buf, ":", 1u);
    posting_view_buf_digits(buf, minute, 2u);
}

void posting_view_buf_length(posting_view_buf *buf, uint32_t seconds) {
    uint32_t unit = seconds % 3600u == 0 ? 3600u : seconds % 60u == 0 ? 60u : 1u;
    posting_view_buf_u64(buf, seconds / unit);
    posting_view_buf_cstr(buf, unit == 3600u ? " h" : unit == 60u ? " min" : " s");
}

void posting_view_buf_id(posting_view_buf *buf, const char *label, const uint8_t id_bytes[EDITORIAL_ID_BYTES]) {
    posting_view_buf_cstr(buf, label);
    posting_view_buf_hex(buf, id_bytes, EDITORIAL_ID_BYTES);
}
