#include <string.h>

#include "lib/base/core/hex.h"
#include "lib/base/core/parse.h"
#include "lib/fmt/sha256/sha256.h"
#include "lib/view/rows/rows.h"
#include "systems/posting/channels/chan_setup/src/chan_setup_internal.h"

enum { CHAN_SETUP_NUMBER_ROOM = sizeof "18446744073709551615" };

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

bool chan_setup_parse_hex_id(core_str_t text, uint8_t out[CHANNELS_ID_BYTES]) {
    return core_hex_read(out, text, CHANNELS_ID_BYTES);
}

void chan_setup_hash_bytes(const void *bytes, size_t len, uint8_t out[SHA256_BYTES]) {
    memset(out, 0, SHA256_BYTES);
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
    if (run->has_hash != 0u) memcpy(audit.value_hash, run->value_hash, sizeof audit.value_hash);
    audit.call_conn = run->call->ticket.conn;
    audit.person = run->call->ticket.person;
    audit.action = run->action;
    audit.caller = run->call->ticket.caller;
    audit.setting_kind = run->setting;
    audit.outcome = spec->outcome;
    audit.reason = spec->reason;
    chan_setup_emit_setup_audited(run->out, &audit);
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
    char room[CHAN_SETUP_NUMBER_ROOM];
    core_buf_t digits;
    CORE_BUF_START(&digits, room);
    core_buf_put_u64(&digits, value);
    for (size_t idx = 0u; idx < core_buf_len(&digits); idx++) chan_setup_buf_raw(buf, &room[idx], 1u);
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
        char out_ch = text[idx];
        if (core_ascii_control((unsigned char)text[idx])) out_ch = ' ';
        chan_setup_buf_raw(buf, &out_ch, 1u);
    }
}
