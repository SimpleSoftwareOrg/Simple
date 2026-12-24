#include <string.h>

#include "systems/posting/editorial/editorial_rules/src/rules_internal.h"

void rules_answer_clear(rules_text_answer *answer) {
    memset(answer, 0, sizeof *answer);
    answer->allowed = 1u;
    answer->reason = RULES_OK;
}

void rules_answer_refuse(rules_text_answer *answer, uint8_t reason, uint32_t offset, uint32_t length) {
    memset(answer, 0, sizeof *answer);
    answer->allowed = 0u;
    answer->reason = reason;
    answer->match_offset = offset;
    answer->match_len = length;
}

static bool match_term_at(rules_span text, size_t start, rules_span term, size_t *out_end) {
    size_t text_off = start;
    size_t term_off = 0;
    while (term_off < term.length) {
        uint32_t text_cp = 0;
        uint32_t term_cp = 0;
        size_t term_w = rules_utf8_next(term.bytes, term.length, term_off, &term_cp);
        size_t text_w = rules_utf8_next(text.bytes, text.length, text_off, &text_cp);
        if (term_w == 0 || text_w == 0 || rules_fold_cp(text_cp) != rules_fold_cp(term_cp)) {
            return false;
        }
        term_off += term_w;
        text_off += text_w;
    }
    *out_end = text_off;
    return true;
}

static bool right_boundary_ok(rules_span text, size_t end_off) {
    uint32_t next_cp = 0;
    if (end_off >= text.length) {
        return true;
    }
    if (rules_utf8_next(text.bytes, text.length, end_off, &next_cp) == 0) {
        return false;
    }
    return !rules_is_word_cp(next_cp);
}

static bool term_found_at(rules_span text, size_t offset, rules_span term, size_t *out_end) {
    if (match_term_at(text, offset, term, out_end) && right_boundary_ok(text, *out_end)) return true;
    return rules_loose_term_at(text, offset, term, out_end) && right_boundary_ok(text, *out_end);
}

static bool find_best_at(const rules_state *state, rules_span text, size_t offset, rules_match_pos *pos) {
    bool found = false;
    for (uint32_t slot = 0; slot < RULES_TERMS_MAX; slot++) {
        const rules_term_entry *entry = &state->terms[slot];
        rules_span term = {.bytes = entry->bytes, .length = entry->length};
        size_t end_off = 0;
        if (entry->used != 1u || entry->length == 0 || entry->length > RULES_TERM_BYTES_MAX) {
            continue;
        }
        if (!term_found_at(text, offset, term, &end_off)) {
            continue;
        }
        if (!found || (end_off - offset) > pos->length) {
            *pos = (rules_match_pos){rules_size_to_u32(offset), rules_size_to_u32(end_off - offset), slot};
            found = true;
        }
    }
    return found;
}

static void record_term_hit(const rules_state *state, rules_match_pos pos, rules_text_answer *answer) {
    const rules_term_entry *entry = &state->terms[pos.slot];
    rules_answer_refuse(answer, RULES_REFUSE_RESTRICTED_TERM, pos.offset, pos.length);
    answer->term_len = entry->length;
    memcpy(answer->term, entry->bytes, entry->length);
}

void rules_scan_terms(const rules_state *state, rules_span text, rules_text_answer *answer) {
    size_t offset = 0;
    while (offset < text.length) {
        uint32_t codepoint = 0;
        size_t width = rules_utf8_next(text.bytes, text.length, offset, &codepoint);
        rules_match_pos pos = {0, 0, 0};
        if (width == 0) {
            rules_answer_refuse(answer, RULES_REFUSE_INVALID_UTF8, rules_size_to_u32(offset), 0);
            return;
        }
        if (!rules_prev_is_word(text.bytes, offset) && find_best_at(state, text, offset, &pos)) {
            record_term_hit(state, pos, answer);
            return;
        }
        offset += width;
    }
}

static bool validate_text_input(const uint8_t *bytes, size_t length, rules_text_answer *answer) {
    size_t bad_offset = 0;
    if (!rules_utf8_validate(bytes, length, &bad_offset)) {
        rules_answer_refuse(answer, RULES_REFUSE_INVALID_UTF8, rules_size_to_u32(bad_offset), 0);
        return false;
    }
    return true;
}

void rules_check_text(const rules_state *state, const uint8_t *bytes, size_t length, rules_text_answer *answer) {
    rules_span text = {.bytes = bytes, .length = length};
    if (answer == NULL) {
        return;
    }
    rules_answer_clear(answer);
    if (state == NULL) {
        rules_answer_refuse(answer, RULES_REFUSE_BAD_INPUT, 0, 0);
        return;
    }
    if (!validate_text_input(bytes, length, answer)) {
        return;
    }
    rules_scan_terms(state, text, answer);
}

static uint8_t check_post_text_args(const rules_state *state, const rules_post_text_req *request) {
    if (state == NULL || request == NULL) {
        return RULES_REFUSE_BAD_INPUT;
    }
    if (request->channel < 1 || request->channel > RULES_CHANNELS_MAX) {
        return RULES_REFUSE_BAD_CHANNEL;
    }
    return RULES_OK;
}

static void scan_post_text(const rules_state *state, uint8_t channel, rules_span text, rules_text_answer *answer) {
    const rules_cadence_set *cadence = NULL;
    if (!validate_text_input(text.bytes, text.length, answer)) {
        return;
    }
    rules_scan_terms(state, text, answer);
    cadence = rules_channel_of(state, channel);
    if (answer->allowed == 1u && cadence != NULL && cadence->forbid_prices == 1u) {
        rules_scan_prices(text, answer);
    }
}

bool rules_forbids_prices(const rules_state *state, uint8_t channel) {
    const rules_cadence_set *cadence = state == NULL ? NULL : rules_channel_of(state, channel);
    return cadence != NULL && cadence->forbid_prices == 1u;
}

void rules_check_post_text(const rules_state *state, const rules_post_text_req *request, rules_text_answer *answer) {
    uint8_t problem = check_post_text_args(state, request);
    rules_span text = {0};
    if (answer == NULL) {
        return;
    }
    rules_answer_clear(answer);
    if (problem != RULES_OK) {
        rules_answer_refuse(answer, problem, 0, 0);
        return;
    }
    text.bytes = request->bytes;
    text.length = request->length;
    scan_post_text(state, request->channel, text, answer);
}

uint8_t rules_posting_reason(uint8_t rules_reason) {
    if (rules_reason == RULES_REFUSE_RESTRICTED_TERM) return POSTING_REASON_RESTRICTED_TERM;
    if (rules_reason == RULES_REFUSE_PRICE) return POSTING_REASON_FORBIDDEN_PRICE;
    if (rules_reason == RULES_REFUSE_INVALID_UTF8) return POSTING_REASON_INVALID_UTF8;
    return POSTING_REASON_BAD_RULE;
}
