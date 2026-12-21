#include <string.h>

#include "lib/view/rows/rows.h"
#include "systems/posting/assist/desk_setup/src/desk_setup_internal.h"

static const char DESK_SETUP_HEX[16] = "0123456789abcdef";
static const char DESK_SETUP_DIGITS[10] = "0123456789";

bool desk_setup_all_zero(const uint8_t *bytes, size_t count) {
    for (size_t idx = 0u; idx < count; idx++) {
        if (bytes[idx] != 0u) return false;
    }
    return true;
}

bool desk_setup_narrow_u8(uint64_t value, uint8_t *out) {
    if (out == NULL || value > UINT8_MAX) return false;
    memcpy(out, &value, sizeof *out);
    return true;
}

bool desk_setup_narrow_u16(uint64_t value, uint16_t *out) {
    if (out == NULL || value > UINT16_MAX) return false;
    memcpy(out, &value, sizeof *out);
    return true;
}

bool desk_setup_narrow_u32(uint64_t value, uint32_t *out) {
    if (out == NULL || value > UINT32_MAX) return false;
    memcpy(out, &value, sizeof *out);
    return true;
}

static bool desk_setup_pb_byte_ok(unsigned char byte, bool first) {
    if (byte >= 'a' && byte <= 'z') return true;
    if (first) return false;
    return (byte >= '0' && byte <= '9') || byte == '_';
}

bool desk_setup_valid_playbook_name(core_str_t text) {
    if (text.ptr == NULL || text.len == 0u || text.len > ASSIST_PLAYBOOK_NAME_MAX) return false;
    for (size_t idx = 0u; idx < text.len; idx++) {
        unsigned char byte = 0u;
        memcpy(&byte, text.ptr + idx, 1u);
        if (!desk_setup_pb_byte_ok(byte, idx == 0u)) return false;
    }
    return true;
}

static uint8_t desk_setup_hex_digit(unsigned char byte) {
    uint32_t value = 255u;
    uint8_t out = 255u;
    if (byte >= '0' && byte <= '9') value = (uint32_t)byte - '0';
    if (byte >= 'a' && byte <= 'f') value = (uint32_t)byte - 'a' + 10u;
    memcpy(&out, &value, 1u);
    return out;
}

bool desk_setup_parse_hex_hash(core_str_t text, uint8_t out[ASSIST_HASH_BYTES]) {
    if (text.ptr == NULL || text.len != ASSIST_HASH_BYTES * 2u) return false;
    for (size_t idx = 0u; idx < ASSIST_HASH_BYTES; idx++) {
        unsigned char first = 0u, second = 0u;
        uint32_t combined;
        memcpy(&first, text.ptr + idx * 2u, 1u);
        memcpy(&second, text.ptr + idx * 2u + 1u, 1u);
        uint8_t high_nib = desk_setup_hex_digit(first);
        uint8_t low_nib = desk_setup_hex_digit(second);
        if (high_nib == 255u || low_nib == 255u) return false;
        combined = ((uint32_t)high_nib << 4) | (uint32_t)low_nib;
        memcpy(&out[idx], &combined, 1u);
    }
    return !desk_setup_all_zero(out, ASSIST_HASH_BYTES);
}

typedef struct desk_setup_reply_ctx {
    core_str_t text;
} desk_setup_reply_ctx;

static void desk_setup_fill_reply(rows *builder, const void *subject) {
    const desk_setup_reply_ctx *ctx = subject;
    rows_begin(builder, 0u);
    rows_text(builder, 0u, ctx->text);
}

void desk_setup_send_reply(ev_out *out, uint64_t conn, core_str_t text, uint8_t is_error) {
    desk_setup_reply_ctx ctx = {.text = text};
    rows_reply reply = {.fill = desk_setup_fill_reply, .subject = &ctx, .is_error = is_error};
    call_reply fixed;
    uint32_t tail_bytes;
    unsigned char *tail;
    if (out == NULL) return;
    tail_bytes = rows_prepare(&reply, conn, &fixed);
    if (tail_bytes > CALL_REPLY_MAX) return;
    tail = desk_setup_emit_call_reply(out, &fixed, tail_bytes);
    if (tail == NULL) return;
    rows_fill(&reply, tail, tail_bytes);
    ev_commit(out);
}

void desk_setup_finish(desk_setup_run *run, const desk_setup_audit_spec *spec) {
    assist_setup_audited audit;
    memset(&audit, 0, sizeof audit);
    if (run->has_hash != 0u) memcpy(audit.value_hash, run->value_hash, ASSIST_HASH_BYTES);
    audit.call_conn = run->call->ticket.conn;
    audit.person = run->call->ticket.person;
    audit.action = run->action;
    audit.caller = run->call->ticket.caller;
    audit.setting_kind = run->setting;
    audit.outcome = spec->outcome;
    audit.reason = spec->reason;
    (void)desk_setup_emit_setup_audited(run->out, &audit);
    desk_setup_send_reply(run->out, run->call->ticket.conn, core_str_from_cstr(spec->text), spec->is_error);
}

void desk_setup_finish_fail(desk_setup_run *run, uint8_t outcome, uint8_t reason, const char *fallback) {
    const char *message = fallback;
    desk_setup_audit_spec spec;
    if (run->reader != NULL && run->reader->text != NULL && core_buf_len(run->reader->text) > 0u) {
        message = core_buf_cstr(run->reader->text);
    }
    spec = (desk_setup_audit_spec){.outcome = outcome, .reason = reason, .is_error = 1u, .text = message};
    desk_setup_finish(run, &spec);
}

void desk_setup_buf_raw(desk_setup_buf *buf, const char *text, size_t len) {
    if (text == NULL || len == 0u) return;
    if (buf->used >= buf->cap || len > buf->cap - buf->used) { buf->overflow = true; return; }
    memcpy(buf->data + buf->used, text, len);
    buf->used += len;
}

void desk_setup_buf_cstr(desk_setup_buf *buf, const char *text) {
    if (text != NULL) desk_setup_buf_raw(buf, text, strlen(text));
}

void desk_setup_buf_u64(desk_setup_buf *buf, uint64_t value) {
    char digits[20];
    size_t count = 0u;
    if (value == 0u) { desk_setup_buf_raw(buf, "0", 1u); return; }
    while (value > 0u && count < sizeof digits) {
        digits[count] = DESK_SETUP_DIGITS[value % 10u];
        count += 1u;
        value /= 10u;
    }
    while (count > 0u) {
        count -= 1u;
        desk_setup_buf_raw(buf, &digits[count], 1u);
    }
}

void desk_setup_buf_kv(desk_setup_buf *buf, const char *label, uint64_t value) {
    desk_setup_buf_cstr(buf, label);
    desk_setup_buf_u64(buf, value);
}

void desk_setup_buf_hex(desk_setup_buf *buf, const uint8_t *bytes, size_t len) {
    char pair[2];
    for (size_t idx = 0u; idx < len; idx++) {
        pair[0] = DESK_SETUP_HEX[(bytes[idx] >> 4) & 0x0Fu];
        pair[1] = DESK_SETUP_HEX[bytes[idx] & 0x0Fu];
        desk_setup_buf_raw(buf, pair, 2u);
    }
}
