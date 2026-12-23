#include <string.h>

#include "systems/posting/editorial/posting_ask/src/posting_ask_internal.h"

static void fill_answered(editorial_posting_answered *answered, const posting_ask_run *run,
                          const posting_ask_answer_spec *spec) {
    memset(answered, 0, sizeof *answered);
    answered->call = *run->call;
    if (spec->post_id != NULL) memcpy(answered->post_id, spec->post_id, EDITORIAL_ID_BYTES);
    if (spec->event_id != NULL) memcpy(answered->event_id, spec->event_id, EDITORIAL_ID_BYTES);
    answered->period_from_utc = spec->period_from_utc;
    answered->period_to_utc = spec->period_to_utc;
    answered->revision = spec->revision;
    answered->count = spec->count;
    answered->refused_count = spec->refused_count;
    answered->tail_bytes = spec->tail_bytes;
    answered->action = run->action;
    answered->outcome = spec->outcome;
    answered->reason = spec->reason;
    answered->has_blob = spec->has_blob;
}

static void emit_audit(const posting_ask_run *run, const posting_ask_answer_spec *spec) {
    editorial_posting_audited audited;
    memset(&audited, 0, sizeof audited);
    if (spec->post_id != NULL) memcpy(audited.post_id, spec->post_id, EDITORIAL_ID_BYTES);
    audited.call_conn = run->call->ticket.conn;
    audited.person = run->call->ticket.person;
    audited.action = run->action;
    audited.caller = run->call->ticket.caller;
    audited.outcome = spec->audit_outcome;
    audited.reason = spec->reason;
    (void)posting_ask_emit_posting_audited(run->out, &audited);
}

void posting_ask_emit_reply(const posting_ask_run *run, const posting_ask_answer_spec *spec) {
    editorial_posting_answered answered;
    unsigned char *tail;
    fill_answered(&answered, run, spec);
    tail = posting_ask_emit_posting_answered(run->out, &answered, spec->tail_bytes);
    if (tail == NULL) return;
    if (spec->tail_bytes > 0 && spec->tail != NULL) memcpy(tail, spec->tail, spec->tail_bytes);
    ev_commit(run->out);
    emit_audit(run, spec);
}

void posting_ask_refuse(const posting_ask_run *run, const uint8_t *post_id, uint8_t outcome, uint8_t reason) {
    uint8_t audit_outcome = POSTING_AUDIT_REFUSED;
    posting_ask_answer_spec spec;
    if (outcome == POSTING_OUTCOME_NOT_FOUND) audit_outcome = POSTING_AUDIT_NOT_FOUND;
    if (outcome == POSTING_OUTCOME_INVALID) audit_outcome = POSTING_AUDIT_INVALID;
    spec = (posting_ask_answer_spec){.post_id = post_id, .outcome = outcome,
                                     .audit_outcome = audit_outcome, .reason = reason};
    posting_ask_emit_reply(run, &spec);
}

void posting_ask_refuse_saying(const posting_ask_run *run, const uint8_t *post_id, uint8_t reason,
                               const posting_view_buf *words) {
    posting_ask_answer_spec spec = {.post_id = post_id, .outcome = POSTING_OUTCOME_REFUSED,
                                    .audit_outcome = POSTING_AUDIT_REFUSED, .reason = reason, .tail = words->data};
    if (words->overflow || !posting_values_narrow_u16(words->used, &spec.tail_bytes)) {
        spec.tail_bytes = 0u;
    }
    posting_ask_emit_reply(run, &spec);
}

uint8_t posting_ask_reason_from_rules(uint8_t rules_reason) {
    if (rules_reason == RULES_REFUSE_RESTRICTED_TERM) return POSTING_REASON_RESTRICTED_TERM;
    if (rules_reason == RULES_REFUSE_PRICE) return POSTING_REASON_FORBIDDEN_PRICE;
    if (rules_reason == RULES_REFUSE_INVALID_UTF8) return POSTING_REASON_INVALID_UTF8;
    return POSTING_REASON_BAD_RULE;
}

uint16_t posting_ask_cut_mask_of(const posting_ask_facts *facts, const posts_entry *entry) {
    const drafting_event *event = drafting_event_find(facts->drafting, entry->event_id);
    if (event == NULL) return 0;
    if (drafting_has_field_lengths(event)) return drafting_event_cut_mask(event);
    return drafting_cut_mask_for_lang(event, entry->lang);
}

uint16_t posting_ask_used_fields_of(const posting_ask_facts *facts, const posts_entry *entry,
                                    uint8_t *has_used) {
    draft_form_aim aim = {.content = facts->content, .channel = entry->channel, .lang = {entry->lang[0], entry->lang[1]}};
    const drafting_event *event;
    if (entry->has_used_fields != 0) {
        *has_used = 1u;
        return entry->used_fields;
    }
    event = drafting_event_find(facts->drafting, entry->event_id);
    if (!drafting_has_field_lengths(event)) {
        *has_used = 0u;
        return 0u;
    }
    *has_used = 1u;
    return drafting_used_fields(event, aim, entry->image_count);
}
