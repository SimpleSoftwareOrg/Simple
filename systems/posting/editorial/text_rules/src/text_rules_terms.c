#include "systems/posting/editorial/text_rules/src/text_rules_internal.h"

typedef struct text_rules_term_pos {
    size_t text_pos;
    size_t term_pos;
    size_t visible;
    size_t seps;
} text_rules_term_pos;

static size_t text_rules_skip_term_sep(text_rules_span term, size_t offset) {
    size_t pos = offset;
    while (pos < term.length) {
        text_rules_sign sign = {0};
        if (!text_rules_sign_at(term, pos, &sign) || !text_rules_is_sep_kind(sign.kind)) {
            break;
        }
        pos += sign.width;
    }
    return pos;
}

static bool text_rules_term_sep_step(text_rules_cursor *cursor, text_rules_span term, text_rules_term_pos *state) {
    bool valid = false;
    size_t end = text_rules_skip_sep(cursor, state->text_pos, &valid);
    if (!valid || end == state->text_pos) {
        return false;
    }
    state->text_pos = end;
    state->term_pos = text_rules_skip_term_sep(term, state->term_pos);
    state->seps += 1u;
    return true;
}

static bool text_rules_term_char_step(text_rules_cursor *cursor, text_rules_sign want, text_rules_term_pos *state) {
    text_rules_sign have = {0};
    if (state->visible > 0 || state->seps > 0) {
        state->text_pos = text_rules_skip_soft(cursor, state->text_pos);
    }
    text_rules_step(cursor);
    if (!text_rules_sign_at(cursor->text, state->text_pos, &have)) {
        return false;
    }
    if (text_rules_fold_cp(have.codepoint) != text_rules_fold_cp(want.codepoint)) {
        return false;
    }
    state->text_pos += have.width;
    state->term_pos += want.width;
    state->visible += 1u;
    return true;
}

static bool text_rules_term_step(text_rules_cursor *cursor, text_rules_span term, text_rules_term_pos *state) {
    text_rules_sign want = {0};
    if (!text_rules_sign_at(term, state->term_pos, &want)) {
        return false;
    }
    if (text_rules_is_sep_kind(want.kind)) {
        return text_rules_term_sep_step(cursor, term, state);
    }
    return text_rules_term_char_step(cursor, want, state);
}

static bool text_rules_match_term_at(text_rules_cursor *cursor, size_t offset, text_rules_span term, size_t *out_end) {
    text_rules_term_pos state = {.text_pos = offset};
    while (state.term_pos < term.length) {
        if (!text_rules_term_step(cursor, term, &state)) {
            return false;
        }
    }
    if (state.visible == 0 && state.seps == 0) {
        return false;
    }
    *out_end = state.text_pos;
    return true;
}

static bool text_rules_term_starts_sep(text_rules_span term) {
    text_rules_sign first = {0};
    return text_rules_sign_at(term, 0, &first) && text_rules_is_sep_kind(first.kind);
}

static bool text_rules_term_matches_here(text_rules_cursor *cursor, size_t offset, text_rules_span term,
                                         size_t *out_end) {
    text_rules_sign lead = {0};
    if (!text_rules_sign_at(cursor->text, offset, &lead)) {
        return false;
    }
    if (text_rules_is_sep_kind(lead.kind) != text_rules_term_starts_sep(term)) {
        return false;
    }
    if (!text_rules_match_term_at(cursor, offset, term, out_end)) {
        return false;
    }
    return text_rules_right_boundary_ok(cursor->text, *out_end);
}

static void text_rules_record_best(text_rules_answer *out, size_t offset, size_t best_len, size_t slot) {
    text_rules_answer_refuse(out, TEXT_RULES_REFUSE_TERM, offset, best_len);
    out->term_slot = slot;
}

static bool text_rules_update_best(size_t offset, size_t end, size_t *best_len, bool *found) {
    size_t span_len = end - offset;
    if (*found && span_len <= *best_len) {
        return false;
    }
    *best_len = span_len;
    *found = true;
    return true;
}

static bool text_rules_best_term_at(text_rules_cursor *cursor, const text_rules_terms *terms, size_t offset,
                                    text_rules_answer *out) {
    bool found = false;
    size_t best_len = 0;
    size_t best_slot = 0;
    for (size_t slot = 0; slot < terms->count; slot++) {
        text_rules_span term = {0};
        size_t end = 0;
        if (!terms->get(terms->context, slot, &term) || term.length == 0 || term.length > TEXT_RULES_TERM_BYTES_MAX) {
            continue;
        }
        if (text_rules_term_matches_here(cursor, offset, term, &end) &&
            text_rules_update_best(offset, end, &best_len, &found)) {
            best_slot = slot;
        }
    }
    if (found) {
        text_rules_record_best(out, offset, best_len, best_slot);
    }
    return found;
}

static bool text_rules_terms_check_input(const text_rules_terms *terms, text_rules_span text, text_rules_answer *out) {
    size_t bad_offset = 0;
    text_rules_answer_clear(out);
    if (!text_rules_utf8_validate(text, &bad_offset)) {
        text_rules_answer_refuse(out, TEXT_RULES_REFUSE_INVALID_UTF8, bad_offset, 0);
        return false;
    }
    return terms != NULL && terms->get != NULL && terms->count > 0;
}

typedef struct text_rules_scan_pos {
    size_t pos;
    bool in_sep_run;
    uint8_t reserved[7];
} text_rules_scan_pos;

static bool text_rules_scan_terms_step(text_rules_cursor *cursor, const text_rules_terms *terms,
                                       text_rules_scan_pos *state, text_rules_answer *out) {
    text_rules_sign sign = {0};
    bool try_here = false;
    text_rules_step(cursor);
    if (!text_rules_sign_at(cursor->text, state->pos, &sign)) {
        return false;
    }
    try_here = text_rules_is_sep_kind(sign.kind) ? !state->in_sep_run
                                                 : text_rules_left_boundary_ok(cursor->text, state->pos);
    state->in_sep_run = text_rules_is_sep_kind(sign.kind);
    if (try_here && text_rules_best_term_at(cursor, terms, state->pos, out)) {
        return false;
    }
    state->pos += sign.width;
    return true;
}

void text_rules_scan_terms(const text_rules_terms *terms, text_rules_span text, text_rules_answer *out) {
    text_rules_cursor cursor;
    text_rules_scan_pos state = {0};
    bool running = true;
    if (out == NULL || !text_rules_terms_check_input(terms, text, out)) {
        return;
    }
    text_rules_cursor_init(&cursor, text, &out->steps);
    while (state.pos < text.length && running) {
        running = text_rules_scan_terms_step(&cursor, terms, &state, out);
    }
}
