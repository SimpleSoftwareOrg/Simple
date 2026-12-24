#include <string.h>

#include "lib/view/rows/rows.h"
#include "systems/posting/editorial/form_setup/form_setup_words.h"
#include "systems/posting/editorial/posting_setup/src/posting_setup_internal.h"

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

void posting_setup_finish_ahead(posting_setup_run *run, const posting_setup_audit_spec *spec, drafting_outlook look) {
    posting_setup_audit_spec told = *spec;
    drafting_ahead ahead;
    core_buf_t text;
    look.state = run->facts.drafting;
    look.content = run->facts.content;
    look.now_utc = run->now_us / 1000000;
    ahead = drafting_look_ahead(&look);
    (void)core_buf_init(&text, run->scratch->reply_buf, sizeof run->scratch->reply_buf);
    core_buf_put_str(&text, core_str_from_cstr(spec->text));
    form_setup_ahead_words(&text, ahead.fresh, ahead.anew);
    told.text = core_buf_cstr(&text);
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
