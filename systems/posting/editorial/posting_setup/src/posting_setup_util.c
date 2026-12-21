#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "lib/view/rows/rows.h"
#include "systems/posting/editorial/posting_setup/src/posting_setup_internal.h"

static const char SETUP_HEX[16] = "0123456789abcdef";
static const char SETUP_DIGITS[10] = "0123456789";

bool posting_setup_all_zero(const uint8_t *bytes, size_t count) {
    for (size_t idx = 0u; idx < count; idx++) {
        if (bytes[idx] != 0u) return false;
    }
    return true;
}

bool posting_setup_narrow_u8(uint64_t value, uint8_t *out) {
    if (out == NULL || value > UINT8_MAX) return false;
    memcpy(out, &value, sizeof *out);
    return true;
}

bool posting_setup_narrow_u16(uint64_t value, uint16_t *out) {
    if (out == NULL || value > UINT16_MAX) return false;
    memcpy(out, &value, sizeof *out);
    return true;
}

bool posting_setup_narrow_u32(uint64_t value, uint32_t *out) {
    if (out == NULL || value > UINT32_MAX) return false;
    memcpy(out, &value, sizeof *out);
    return true;
}

bool posting_setup_narrow_i32(int64_t value, int32_t *out) {
    uint64_t mag64 = 0u;
    uint32_t mag = 0u;
    int32_t signed_val = 0;
    if (out == NULL || value < INT32_MIN || value > INT32_MAX) return false;
    if (value == INT32_MIN) { *out = INT32_MIN; return true; }
    mag64 = value >= 0 ? (uint64_t)value : (0u - (uint64_t)value);
    memcpy(&mag, &mag64, sizeof mag);
    memcpy(&signed_val, &mag, sizeof signed_val);
    *out = value >= 0 ? signed_val : -signed_val;
    return true;
}

static bool posting_setup_name_byte_ok(unsigned char byte) {
    if ((byte >= 'a' && byte <= 'z') || (byte >= '0' && byte <= '9')) return true;
    return byte == '_' || byte == '-';
}

bool posting_setup_valid_name(core_str_t text) {
    if (text.ptr == NULL || text.len == 0u || text.len > EDITORIAL_CHANNEL_NAME_MAX) return false;
    for (size_t idx = 0u; idx < text.len; idx++) {
        unsigned char byte = 0u;
        memcpy(&byte, text.ptr + idx, 1u);
        if (!posting_setup_name_byte_ok(byte)) return false;
    }
    return true;
}

bool posting_setup_valid_lang(core_str_t text) {
    unsigned char pair[2] = {0u, 0u};
    if (text.ptr == NULL || text.len != EDITORIAL_LANG_BYTES) return false;
    memcpy(pair, text.ptr, 2u);
    return pair[0] >= 'a' && pair[0] <= 'z' && pair[1] >= 'a' && pair[1] <= 'z';
}

static bool posting_setup_printable_ascii(core_str_t text) {
    for (size_t idx = 0u; idx < text.len; idx++) {
        unsigned char byte = 0u;
        memcpy(&byte, text.ptr + idx, 1u);
        if (byte < 0x21u || byte > 0x7Eu) return false;
    }
    return true;
}

bool posting_setup_valid_https_url(core_str_t text) {
    unsigned char lead = 0u;
    if (text.ptr == NULL || text.len < 9u || text.len > EDITORIAL_IMAGE_BASE_MAX) return false;
    if (memcmp(text.ptr, "https://", 8u) != 0) return false;
    memcpy(&lead, text.ptr + 8u, 1u);
    return lead != '/' && lead != '?' && lead != '#' && posting_setup_printable_ascii(text);
}

bool posting_setup_valid_route_val(core_str_t text) {
    if (text.ptr == NULL || text.len == 0u || text.len > EDITORIAL_ROUTE_ID_BYTES_MAX) return false;
    return posting_setup_printable_ascii(text);
}

static size_t posting_setup_utf8_cont(const unsigned char *buf, size_t need) {
    for (size_t idx = 1u; idx < need; idx++) {
        if ((buf[idx] & 0xC0u) != 0x80u) return 0u;
    }
    return need;
}

static size_t posting_setup_utf8_three(const unsigned char *buf, size_t avail) {
    if (avail < 3u) return 0u;
    if ((buf[0] == 0xE0u && buf[1] < 0xA0u) || (buf[0] == 0xEDu && buf[1] > 0x9Fu)) return 0u;
    return posting_setup_utf8_cont(buf, 3u);
}

static size_t posting_setup_utf8_four(const unsigned char *buf, size_t avail) {
    if (avail < 4u) return 0u;
    if ((buf[0] == 0xF0u && buf[1] < 0x90u) || (buf[0] == 0xF4u && buf[1] > 0x8Fu)) return 0u;
    return posting_setup_utf8_cont(buf, 4u);
}

static size_t posting_setup_utf8_wide(const unsigned char *buf, size_t avail) {
    if (buf[0] >= 0xE0u && buf[0] <= 0xEFu) return posting_setup_utf8_three(buf, avail);
    if (buf[0] >= 0xF0u && buf[0] <= 0xF4u) return posting_setup_utf8_four(buf, avail);
    return 0u;
}

static size_t posting_setup_utf8_step(const char *text, size_t len, size_t pos) {
    unsigned char buf[4] = {0u, 0u, 0u, 0u};
    size_t avail = len - pos < 4u ? len - pos : 4u;
    memcpy(buf, text + pos, avail);
    if (buf[0] < 0x80u) return buf[0] == 0u ? 0u : 1u;
    if (buf[0] >= 0xC2u && buf[0] <= 0xDFu && avail >= 2u) return posting_setup_utf8_cont(buf, 2u);
    return posting_setup_utf8_wide(buf, avail);
}

bool posting_setup_valid_term_text(core_str_t text) {
    size_t pos = 0u;
    if (text.ptr == NULL || text.len == 0u || text.len > EDITORIAL_RULE_TERM_MAX) return false;
    while (pos < text.len) {
        unsigned char byte = 0u;
        size_t width = posting_setup_utf8_step(text.ptr, text.len, pos);
        memcpy(&byte, text.ptr + pos, 1u);
        if (width == 0u || byte < 0x20u || byte == 0x7Fu) return false;
        pos += width;
    }
    return true;
}

static uint8_t posting_setup_hex_digit(unsigned char byte) {
    uint32_t value = 255u;
    uint8_t out = 255u;
    if (byte >= '0' && byte <= '9') value = (uint32_t)byte - '0';
    if (byte >= 'a' && byte <= 'f') value = (uint32_t)byte - 'a' + 10u;
    memcpy(&out, &value, 1u);
    return out;
}

bool posting_setup_parse_hex_id(core_str_t text, uint8_t out[EDITORIAL_ID_BYTES]) {
    if (text.ptr == NULL || text.len != EDITORIAL_ID_BYTES * 2u) return false;
    for (size_t idx = 0u; idx < EDITORIAL_ID_BYTES; idx++) {
        unsigned char pair[2] = {0u, 0u};
        uint32_t combined;
        memcpy(pair, text.ptr + idx * 2u, 2u);
        uint8_t high_nib = posting_setup_hex_digit(pair[0]);
        uint8_t low_nib = posting_setup_hex_digit(pair[1]);
        if (high_nib == 255u || low_nib == 255u) return false;
        combined = ((uint32_t)high_nib << 4) | (uint32_t)low_nib;
        memcpy(&out[idx], &combined, 1u);
    }
    return true;
}

void posting_setup_hash_bytes(const void *bytes, size_t len, uint8_t out[EDITORIAL_HASH_BYTES]) {
    memset(out, 0, EDITORIAL_HASH_BYTES);
    (void)sha256_of(bytes, len, out);
}

typedef struct posting_setup_reply_ctx {
    core_str_t text;
} posting_setup_reply_ctx;

static void posting_setup_fill_reply(rows *builder, const void *subject) {
    const posting_setup_reply_ctx *ctx = subject;
    rows_begin(builder, 0u);
    rows_text(builder, 0u, ctx->text);
}

void posting_setup_send_reply(ev_out *out, uint64_t conn, core_str_t text, uint8_t is_error) {
    posting_setup_reply_ctx ctx = {.text = text};
    rows_reply reply = {.fill = posting_setup_fill_reply, .subject = &ctx, .is_error = is_error};
    call_reply fixed;
    uint32_t tail_bytes;
    unsigned char *tail;
    if (out == NULL) return;
    tail_bytes = rows_prepare(&reply, conn, &fixed);
    if (tail_bytes > CALL_REPLY_MAX) return;
    tail = posting_setup_emit_call_reply(out, &fixed, tail_bytes);
    if (tail == NULL) return;
    rows_fill(&reply, tail, tail_bytes);
    ev_commit(out);
}

void posting_setup_emit_audit(const posting_setup_run *run, uint8_t outcome, uint8_t reason) {
    editorial_setup_audited audit;
    memset(&audit, 0, sizeof audit);
    if (run->has_hash != 0u) memcpy(audit.value_hash, run->value_hash, EDITORIAL_HASH_BYTES);
    audit.call_conn = run->call->ticket.conn;
    audit.person = run->call->ticket.person;
    audit.action = run->action;
    audit.caller = run->call->ticket.caller;
    audit.setting_kind = run->setting;
    audit.outcome = outcome;
    audit.reason = reason;
    (void)posting_setup_emit_setup_audited(run->out, &audit);
}

void posting_setup_finish(posting_setup_run *run, const posting_setup_audit_spec *spec) {
    posting_setup_emit_audit(run, spec->outcome, spec->reason);
    posting_setup_send_reply(run->out, run->call->ticket.conn, core_str_from_cstr(spec->text), spec->is_error);
}

void posting_setup_finish_fail(posting_setup_run *run, uint8_t outcome, uint8_t reason, const char *fallback) {
    const char *message = fallback;
    posting_setup_audit_spec spec;
    if (run->reader != NULL && run->reader->text != NULL && core_buf_len(run->reader->text) > 0u) {
        message = core_buf_cstr(run->reader->text);
    }
    spec = (posting_setup_audit_spec){.outcome = outcome, .reason = reason, .is_error = 1u, .text = message};
    posting_setup_finish(run, &spec);
}

void posting_setup_buf_raw(posting_setup_buf *buf, const char *text, size_t len) {
    if (text == NULL || len == 0u) return;
    if (buf->used >= buf->cap || len > buf->cap - buf->used) { buf->overflow = true; return; }
    memcpy(buf->data + buf->used, text, len);
    buf->used += len;
}

void posting_setup_buf_cstr(posting_setup_buf *buf, const char *text) {
    if (text != NULL) posting_setup_buf_raw(buf, text, strlen(text));
}

void posting_setup_buf_u64(posting_setup_buf *buf, uint64_t value) {
    char digits[20];
    size_t count = 0u;
    if (value == 0u) { posting_setup_buf_raw(buf, "0", 1u); return; }
    while (value > 0u && count < sizeof digits) {
        digits[count] = SETUP_DIGITS[value % 10u];
        count += 1u;
        value /= 10u;
    }
    while (count > 0u) {
        count -= 1u;
        posting_setup_buf_raw(buf, &digits[count], 1u);
    }
}

void posting_setup_buf_i64(posting_setup_buf *buf, int64_t value) {
    if (value < 0) {
        posting_setup_buf_raw(buf, "-", 1u);
        posting_setup_buf_u64(buf, 0u - (uint64_t)value);
        return;
    }
    posting_setup_buf_u64(buf, (uint64_t)value);
}

void posting_setup_buf_hex(posting_setup_buf *buf, const uint8_t *bytes, size_t len) {
    char pair[2];
    for (size_t idx = 0u; idx < len; idx++) {
        pair[0] = SETUP_HEX[(bytes[idx] >> 4) & 0x0Fu];
        pair[1] = SETUP_HEX[bytes[idx] & 0x0Fu];
        posting_setup_buf_raw(buf, pair, 2u);
    }
}
