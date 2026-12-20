#include <string.h>

#include "systems/posting/editorial/posting_ask/src/posting_ask_internal.h"

static const char HEX_DIGITS[16] = "0123456789abcdef";

bool posting_ask_all_zero(const void *bytes, size_t len) {
    const uint8_t *raw = bytes;
    for (size_t idx = 0; idx < len; idx++) {
        if (raw[idx] != 0) return false;
    }
    return true;
}

static uint8_t hex_nibble(unsigned char ch_byte) {
    uint32_t value;
    uint8_t out = 255u;
    if (ch_byte >= '0' && ch_byte <= '9') {
        value = (uint32_t)(ch_byte - '0');
        (void)posting_ask_narrow_u8(value, &out);
    } else if (ch_byte >= 'a' && ch_byte <= 'f') {
        value = (uint32_t)(ch_byte - 'a') + 10u;
        (void)posting_ask_narrow_u8(value, &out);
    }
    return out;
}

bool posting_ask_parse_hex(core_str_t text, uint8_t *out, size_t out_bytes) {
    if (text.ptr == NULL || out == NULL || text.len != out_bytes * 2u) return false;
    for (size_t idx = 0; idx < out_bytes; idx++) {
        uint8_t high = hex_nibble((unsigned char)text.ptr[idx * 2u]);
        uint8_t low = hex_nibble((unsigned char)text.ptr[idx * 2u + 1u]);
        uint32_t joined;
        if (high == 255u || low == 255u) return false;
        joined = ((uint32_t)high << 4) | (uint32_t)low;
        if (!posting_ask_narrow_u8(joined, &out[idx])) return false;
    }
    return !posting_ask_all_zero(out, out_bytes);
}

void posting_ask_format_hex(const uint8_t *bytes, size_t len, char *out) {
    for (size_t idx = 0; idx < len; idx++) {
        out[idx * 2u] = HEX_DIGITS[(bytes[idx] >> 4) & 0x0Fu];
        out[idx * 2u + 1u] = HEX_DIGITS[bytes[idx] & 0x0Fu];
    }
}

bool posting_ask_narrow_u16(size_t value, uint16_t *out) {
    if (value > UINT16_MAX) return false;
    memcpy(out, &value, sizeof *out);
    return true;
}

bool posting_ask_narrow_u32(size_t value, uint32_t *out) {
    if (value > UINT32_MAX) return false;
    memcpy(out, &value, sizeof *out);
    return true;
}

bool posting_ask_narrow_u8(uint64_t value, uint8_t *out) {
    if (value > UINT8_MAX) return false;
    memcpy(out, &value, sizeof *out);
    return true;
}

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

uint8_t posting_ask_reason_from_rules(uint8_t rules_reason) {
    if (rules_reason == RULES_REFUSE_RESTRICTED_TERM) return POSTING_REASON_RESTRICTED_TERM;
    if (rules_reason == RULES_REFUSE_PRICE) return POSTING_REASON_FORBIDDEN_PRICE;
    if (rules_reason == RULES_REFUSE_INVALID_UTF8) return POSTING_REASON_INVALID_UTF8;
    return POSTING_REASON_BAD_RULE;
}

uint16_t posting_ask_cut_mask_of(const posting_ask_facts *facts, const posts_entry *entry) {
    const drafting_event *event = drafting_event_find(facts->drafting, entry->event_id);
    if (event == NULL) return 0;
    return drafting_cut_mask_for_lang(event, entry->lang);
}

uint16_t posting_ask_used_fields_of(const posting_ask_facts *facts, const posts_entry *entry,
                                    uint8_t *has_used) {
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
    return drafting_used_fields(event, entry->lang, entry->image_count);
}
