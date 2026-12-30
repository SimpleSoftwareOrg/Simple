#include <string.h>

#include "lib/base/core/units.h"
#include "lib/view/rows/rows.h"
#include "systems/posting/editorial/form_setup/form_setup_words.h"
#include "systems/posting/editorial/posting_setup/src/posting_setup_internal.h"
#include "systems/posting/editorial/posting_setup/src/posting_setup_switch.h"
#include "systems/posting/shared/posting_channel_mode/posting_channel_mode.h"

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
    posting_setup_emit_setup_audited(run->out, &audit);
}

void posting_setup_finish(posting_setup_run *run, const posting_setup_audit_spec *spec) {
    posting_setup_emit_audit(run, spec->outcome, spec->reason);
    posting_setup_send_reply(run->out, run->call->ticket.conn, core_str_from_cstr(spec->text), spec->is_error);
}

static bool is_shut_by(const posting_content_state *content, uint8_t channel, const drafting_outlook *look) {
    const posting_content_channel *before = &content->channels[channel - 1u];
    const uint8_t enabled = look->channel != NULL ? look->channel->enabled : look->desc->enabled;
    if (enabled == 0 || content->last_look.channels[channel - 1u].is_disabled != 0) return true;
    return look->desc != NULL && before->has_desc != 0 && look->desc->service != before->desc.service;
}

static void add_the_mode(const posting_setup_run *run, const drafting_outlook *look, size_t used) {
    const uint8_t channel = look->channel != NULL ? look->channel->channel : look->desc->channel;
    const posting_content_channel *before = &run->facts.content->channels[channel - 1u];
    const uint8_t said = before->mode_said;
    const uint8_t is_shut = is_shut_by(run->facts.content, channel, look) ? 1u : 0u;
    const posting_setup_switch facts = {.from = &run->facts, .now_us = run->now_us, .channel = channel, .is_shut = is_shut,
                                        .said_before = said,
                                        .said_after = look->channel != NULL ? posting_channel_mode_by_setting(said, look->channel->mode)
                                                                             : posting_channel_mode_by_descriptor(said, look->desc->mode)};
    posting_view_buf names = {.data = run->scratch->show_buf, .cap = sizeof run->scratch->show_buf - 1u, .used = used};
    posting_setup_switch_put_answer(&names, &facts);
    names.data[names.used] = '\0';
}

void posting_setup_finish_ahead(posting_setup_run *run, const posting_setup_audit_spec *spec, drafting_outlook look) {
    posting_setup_audit_spec told = *spec;
    drafting_ahead ahead;
    core_buf_t text;
    look.state = run->facts.drafting;
    look.content = run->facts.content;
    look.now_utc = run->now_us / CORE_MICROS_PER_SECOND;
    ahead = drafting_look_ahead(&look);
    CORE_BUF_START(&text, run->scratch->show_buf);
    core_buf_put_str(&text, core_str_from_cstr(spec->text));
    form_setup_ahead_words(&text, ahead.fresh, ahead.anew);
    told.text = core_buf_cstr(&text);
    if (look.channel != NULL || look.desc != NULL) add_the_mode(run, &look, core_buf_len(&text));
    posting_setup_finish(run, &told);
}

static posting_out_first first_of(const editorial_route_ids_set *item) {
    posting_out_first first = {.route_id = item->route_id, .channel = item->channel};
    for (uint32_t index = 0u; index < item->id_count && index < EDITORIAL_ROUTE_IDS_MAX; index++) {
        if (item->kinds[index] == EDITORIAL_ROUTE_ID_OTHER) first.has_address = 1u;
        else first.has_place = 1u;
    }
    return first;
}

void posting_setup_finish_first(posting_setup_run *run, const posting_setup_audit_spec *spec, const editorial_route_ids_set *item) {
    const posting_out_first first = first_of(item);
    const posting_content_state *content = run->facts.content;
    const uint16_t route = item->route_id;
    const uint8_t channel = route != 0u ? content->places.routes[route - 1u].channel : item->channel;
    posting_setup_switch facts = {.from = &run->facts, .now_us = run->now_us, .channel = channel};
    posting_view_buf text = {.data = run->scratch->show_buf, .cap = sizeof run->scratch->show_buf - 1u};
    posting_setup_audit_spec told = *spec;
    posting_view_buf_cstr(&text, spec->text);
    if (channel != 0u) {
        const posting_last_look_channel *look = &content->last_look.channels[channel - 1u];
        facts.is_shut = look->is_switched_off != 0u || look->is_disabled != 0u ? 1u : 0u;
        posting_setup_switch_put_first(&text, &facts, &first);
    }
    text.data[text.used] = '\0';
    told.text = text.data;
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
