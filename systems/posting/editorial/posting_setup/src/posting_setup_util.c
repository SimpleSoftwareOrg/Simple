#include <string.h>

#include "lib/view/rows/rows.h"
#include "systems/posting/editorial/form_setup/form_setup_words.h"
#include "systems/posting/editorial/posting_setup/src/posting_setup_internal.h"

static const char SETUP_HEX[16] = "0123456789abcdef";
static const char SETUP_DIGITS[10] = "0123456789";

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

static bool goes_back_to_simple(const posting_setup_run *run, const drafting_outlook *look, posting_setup_back *facts) {
    const uint8_t mode = look->channel != NULL ? look->channel->mode : look->desc->mode;
    const uint8_t enabled = look->channel != NULL ? look->channel->enabled : look->desc->enabled;
    *facts = (posting_setup_back){.posts = run->facts.posts, .rules = run->facts.rules, .week_batch = run->facts.week_batch,
                               .content = run->facts.content, .schedule = run->facts.schedule, .now_us = run->now_us,
                               .channel = look->channel != NULL ? look->channel->channel : look->desc->channel,
                               .is_off = enabled == 0 ? 1u : 0u};
    return mode == EDITORIAL_MODE_API && schedule_channel_mode(facts->schedule, facts->channel) != EDITORIAL_MODE_API;
}

static void add_what_goes_out(const posting_setup_run *run, const drafting_outlook *look, size_t used) {
    posting_view_buf names = {.data = run->scratch->show_buf, .cap = sizeof run->scratch->show_buf - 1u, .used = used};
    posting_setup_back facts;
    if (look->channel == NULL && look->desc == NULL) return;
    if (goes_back_to_simple(run, look, &facts)) posting_setup_put_back(&names, &facts);
    names.data[names.used] = '\0';
}

void posting_setup_finish_ahead(posting_setup_run *run, const posting_setup_audit_spec *spec, drafting_outlook look) {
    posting_setup_audit_spec told = *spec;
    drafting_ahead ahead;
    core_buf_t text;
    look.state = run->facts.drafting;
    look.content = run->facts.content;
    look.now_utc = run->now_us / 1000000;
    ahead = drafting_look_ahead(&look);
    (void)core_buf_init(&text, run->scratch->show_buf, sizeof run->scratch->show_buf);
    core_buf_put_str(&text, core_str_from_cstr(spec->text));
    form_setup_ahead_words(&text, ahead.fresh, ahead.anew);
    told.text = core_buf_cstr(&text);
    add_what_goes_out(run, &look, core_buf_len(&text));
    posting_setup_finish(run, &told);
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
