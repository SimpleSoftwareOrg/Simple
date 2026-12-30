#include <string.h>

#include "systems/posting/editorial/editorial_rules/src/rules_internal.h"
#include "systems/posting/editorial/text_rules/text_rules.h"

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

static bool rules_term_get(const void *context, size_t slot, text_rules_span *term) {
    const rules_state *state = context;
    const rules_term_entry *entry = NULL;
    if (state == NULL || slot >= RULES_TERMS_MAX) {
        return false;
    }
    entry = &state->terms[slot];
    if (entry->used != 1u || entry->length == 0 || entry->length > RULES_TERM_BYTES_MAX) {
        return false;
    }
    *term = (text_rules_span){entry->bytes, entry->length};
    return true;
}

static uint8_t rules_map_text_reason(uint8_t reason) {
    if (reason == TEXT_RULES_REFUSE_TERM) {
        return RULES_REFUSE_RESTRICTED_TERM;
    }
    if (reason == TEXT_RULES_REFUSE_PRICE) {
        return RULES_REFUSE_PRICE;
    }
    if (reason == TEXT_RULES_REFUSE_INVALID_UTF8) {
        return RULES_REFUSE_INVALID_UTF8;
    }
    return RULES_OK;
}

static void rules_apply_text_result(const rules_state *state, const text_rules_answer *found,
                                    rules_text_answer *answer) {
    uint8_t reason = rules_map_text_reason(found->reason);
    if (found->allowed == 1u) {
        return;
    }
    rules_answer_refuse(answer, reason, rules_size_to_u32(found->match_offset),
                        rules_size_to_u32(found->match_len));
    if (reason == RULES_REFUSE_RESTRICTED_TERM && state != NULL && found->term_slot < RULES_TERMS_MAX) {
        const rules_term_entry *entry = &state->terms[found->term_slot];
        answer->term_len = entry->length;
        memcpy(answer->term, entry->bytes, entry->length);
    }
}

void rules_check_text(const rules_state *state, const uint8_t *bytes, size_t length, rules_text_answer *answer) {
    text_rules_terms terms = {.context = state, .get = rules_term_get, .count = RULES_TERMS_MAX};
    text_rules_span text = {.bytes = bytes, .length = length};
    text_rules_answer found = {0};
    if (answer == NULL) {
        return;
    }
    rules_answer_clear(answer);
    if (state == NULL) {
        rules_answer_refuse(answer, RULES_REFUSE_BAD_INPUT, 0, 0);
        return;
    }
    text_rules_scan_terms(&terms, text, &found);
    rules_apply_text_result(state, &found, answer);
}

void rules_check_prices(const uint8_t *bytes, size_t length, rules_text_answer *answer) {
    text_rules_span text = {.bytes = bytes, .length = length};
    text_rules_answer found = {0};
    if (answer == NULL) {
        return;
    }
    rules_answer_clear(answer);
    text_rules_scan_prices(text, &found);
    rules_apply_text_result(NULL, &found, answer);
}

static uint8_t rules_check_post_text_args(const rules_state *state, const rules_post_text_req *request) {
    if (state == NULL || request == NULL) {
        return RULES_REFUSE_BAD_INPUT;
    }
    if (request->channel < 1 || request->channel > RULES_CHANNELS_MAX) {
        return RULES_REFUSE_BAD_CHANNEL;
    }
    return RULES_OK;
}

void rules_check_post_text(const rules_state *state, const rules_post_text_req *request, rules_text_answer *answer) {
    uint8_t problem = rules_check_post_text_args(state, request);
    const rules_cadence_set *cadence = NULL;
    if (answer == NULL) {
        return;
    }
    if (problem != RULES_OK) {
        rules_answer_refuse(answer, problem, 0, 0);
        return;
    }
    rules_check_text(state, request->bytes, request->length, answer);
    cadence = rules_channel_of(state, request->channel);
    if (answer->allowed == 1u && cadence != NULL && cadence->forbid_prices == 1u) {
        rules_check_prices(request->bytes, request->length, answer);
    }
}

bool rules_refuse_text(const void *rules, core_str_t text, uint8_t channel) {
    const rules_post_text_req ask = {.bytes = (const uint8_t *)text.ptr, .length = text.len, .channel = channel};
    rules_text_answer answer;
    if (rules == NULL || text.ptr == NULL) return false;
    rules_check_post_text(rules, &ask, &answer);
    return answer.allowed != 1u;
}

bool rules_found_in_text(const rules_state *state, const uint8_t *bytes, size_t length,
                         const rules_text_answer *found) {
    rules_text_answer check;
    if (state == NULL || bytes == NULL || length == 0u || found == NULL) return false;
    if (found->reason != RULES_REFUSE_RESTRICTED_TERM || found->term_len == 0u) return false;
    rules_check_text(state, bytes, length, &check);
    if (check.allowed != 0u || check.reason != RULES_REFUSE_RESTRICTED_TERM) return false;
    return check.term_len == found->term_len && memcmp(check.term, found->term, found->term_len) == 0;
}

uint8_t rules_posting_reason(uint8_t rules_reason) {
    if (rules_reason == RULES_REFUSE_RESTRICTED_TERM) {
        return POSTING_REASON_RESTRICTED_TERM;
    }
    if (rules_reason == RULES_REFUSE_PRICE) {
        return POSTING_REASON_FORBIDDEN_PRICE;
    }
    if (rules_reason == RULES_REFUSE_INVALID_UTF8) {
        return POSTING_REASON_INVALID_UTF8;
    }
    return POSTING_REASON_BAD_RULE;
}
