#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "lib/view/rows/rows.h"
#include "systems/posting/channels/chan_setup/src/chan_setup_internal.h"

static const char CHAN_SETUP_DIGITS[10] = "0123456789";

bool chan_setup_all_zero(const uint8_t *bytes, size_t count) {
    for (size_t idx = 0u; idx < count; idx++) {
        if (bytes[idx] != 0u) return false;
    }
    return true;
}

bool chan_setup_narrow_u8(uint64_t value, uint8_t *out) {
    if (out == NULL || value > UINT8_MAX) return false;
    memcpy(out, &value, sizeof *out);
    return true;
}

bool chan_setup_narrow_u16(uint64_t value, uint16_t *out) {
    if (out == NULL || value > UINT16_MAX) return false;
    memcpy(out, &value, sizeof *out);
    return true;
}

bool chan_setup_narrow_u32(uint64_t value, uint32_t *out) {
    if (out == NULL || value > UINT32_MAX) return false;
    memcpy(out, &value, sizeof *out);
    return true;
}

static uint8_t chan_setup_hex_digit(unsigned char byte) {
    uint32_t value = 255u;
    uint8_t out = 255u;
    if (byte >= '0' && byte <= '9') value = (uint32_t)byte - '0';
    if (byte >= 'a' && byte <= 'f') value = (uint32_t)byte - 'a' + 10u;
    memcpy(&out, &value, 1u);
    return out;
}

bool chan_setup_parse_hex_id(core_str_t text, uint8_t out[CHANNELS_ID_BYTES]) {
    if (text.ptr == NULL || text.len != CHANNELS_ID_BYTES * 2u) return false;
    for (size_t idx = 0u; idx < CHANNELS_ID_BYTES; idx++) {
        unsigned char first = 0u, second = 0u;
        uint32_t combined;
        memcpy(&first, text.ptr + idx * 2u, 1u);
        memcpy(&second, text.ptr + idx * 2u + 1u, 1u);
        uint8_t high_nib = chan_setup_hex_digit(first);
        uint8_t low_nib = chan_setup_hex_digit(second);
        if (high_nib == 255u || low_nib == 255u) return false;
        combined = ((uint32_t)high_nib << 4) | (uint32_t)low_nib;
        memcpy(&out[idx], &combined, 1u);
    }
    return true;
}

void chan_setup_hash_bytes(const void *bytes, size_t len, uint8_t out[32]) {
    memset(out, 0, 32u);
    (void)sha256_of(bytes, len, out);
}

typedef struct chan_setup_reply_ctx {
    core_str_t text;
} chan_setup_reply_ctx;

static void chan_setup_fill_reply(rows *builder, const void *subject) {
    const chan_setup_reply_ctx *ctx = subject;
    rows_begin(builder, 0u);
    rows_text(builder, 0u, ctx->text);
}

void chan_setup_send_reply(ev_out *out, uint64_t conn, core_str_t text, uint8_t is_error) {
    chan_setup_reply_ctx ctx = {.text = text};
    rows_reply reply = {.fill = chan_setup_fill_reply, .subject = &ctx, .is_error = is_error};
    call_reply fixed;
    uint32_t tail_bytes;
    unsigned char *tail;
    if (out == NULL) return;
    tail_bytes = rows_prepare(&reply, conn, &fixed);
    if (tail_bytes > CALL_REPLY_MAX) return;
    tail = chan_setup_emit_call_reply(out, &fixed, tail_bytes);
    if (tail == NULL) return;
    rows_fill(&reply, tail, tail_bytes);
    ev_commit(out);
}

void chan_setup_finish(chan_setup_run *run, const chan_setup_audit_spec *spec) {
    channels_setup_audited audit;
    memset(&audit, 0, sizeof audit);
    if (run->has_hash != 0u) memcpy(audit.value_hash, run->value_hash, 32u);
    audit.call_conn = run->call->ticket.conn;
    audit.person = run->call->ticket.person;
    audit.action = run->action;
    audit.caller = run->call->ticket.caller;
    audit.setting_kind = run->setting;
    audit.outcome = spec->outcome;
    audit.reason = spec->reason;
    (void)chan_setup_emit_setup_audited(run->out, &audit);
    chan_setup_send_reply(run->out, run->call->ticket.conn, core_str_from_cstr(spec->text), spec->is_error);
}

void chan_setup_finish_fail(chan_setup_run *run, uint8_t outcome, uint8_t reason, const char *fallback) {
    const char *message = fallback;
    chan_setup_audit_spec spec;
    if (run->reader != NULL && run->reader->text != NULL && core_buf_len(run->reader->text) > 0u) {
        message = core_buf_cstr(run->reader->text);
    }
    spec = (chan_setup_audit_spec){.outcome = outcome, .reason = reason, .is_error = 1u, .text = message};
    chan_setup_finish(run, &spec);
}

void chan_setup_buf_raw(chan_setup_buf *buf, const char *text, size_t len) {
    if (text == NULL || len == 0u) return;
    if (buf->used >= buf->cap || len > buf->cap - buf->used) { buf->overflow = true; return; }
    memcpy(buf->data + buf->used, text, len);
    buf->used += len;
}

void chan_setup_buf_cstr(chan_setup_buf *buf, const char *text) {
    if (text != NULL) chan_setup_buf_raw(buf, text, strlen(text));
}

void chan_setup_buf_u64(chan_setup_buf *buf, uint64_t value) {
    char digits[20];
    size_t count = 0u;
    if (value == 0u) { chan_setup_buf_raw(buf, "0", 1u); return; }
    while (value > 0u && count < sizeof digits) {
        digits[count] = CHAN_SETUP_DIGITS[value % 10u];
        count += 1u;
        value /= 10u;
    }
    while (count > 0u) {
        count -= 1u;
        chan_setup_buf_raw(buf, &digits[count], 1u);
    }
}

void chan_setup_buf_kv(chan_setup_buf *buf, const char *label, uint64_t value) {
    chan_setup_buf_cstr(buf, label);
    chan_setup_buf_u64(buf, value);
}

void chan_setup_buf_i64(chan_setup_buf *buf, int64_t value) {
    if (value < 0) {
        chan_setup_buf_raw(buf, "-", 1u);
        chan_setup_buf_u64(buf, 0u - (uint64_t)value);
        return;
    }
    chan_setup_buf_u64(buf, (uint64_t)value);
}

void chan_setup_buf_plain(chan_setup_buf *buf, const char *text, size_t len) {
    for (size_t idx = 0u; idx < len; idx++) {
        unsigned char byte = (unsigned char)text[idx];
        char out_ch = ' ';
        if (byte >= 0x20u && byte != 0x7Fu) out_ch = text[idx];
        chan_setup_buf_raw(buf, &out_ch, 1u);
    }
}
