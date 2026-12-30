#include <string.h>

#include "systems/posting/editorial/text_rules/src/text_rules_internal.h"

enum {
    TEXT_RULES_DOTS_LEN = 3,
    TEXT_RULES_QUOTE_TRUNC_SIGNS = TEXT_RULES_QUOTE_SIGNS_MAX - TEXT_RULES_DOTS_LEN
};

typedef struct text_rules_quote_state {
    char *out;
    size_t cap;
    size_t used;
    size_t signs;
    size_t fit_used;
    size_t fit_signs;
    bool truncated;
    uint8_t reserved[7];
} text_rules_quote_state;

static bool text_rules_quote_clamp(text_rules_span text, text_rules_place place, size_t *out_end) {
    if (text.bytes == NULL || place.offset > text.length) {
        return false;
    }
    if (place.length > text.length - place.offset) {
        *out_end = text.length;
        return true;
    }
    *out_end = place.offset + place.length;
    return true;
}

static bool text_rules_quote_append(text_rules_quote_state *state, text_rules_span text, size_t pos, size_t width) {
    if (state->signs >= TEXT_RULES_QUOTE_SIGNS_MAX || width > state->cap - 1u - state->used) {
        state->truncated = true;
        return false;
    }
    memcpy(state->out + state->used, text.bytes + pos, width);
    state->used += width;
    state->signs += 1u;
    if (state->signs <= TEXT_RULES_QUOTE_TRUNC_SIGNS && state->used + TEXT_RULES_DOTS_LEN <= state->cap - 1u) {
        state->fit_used = state->used;
        state->fit_signs = state->signs;
    }
    return true;
}

static size_t text_rules_quote_finish(text_rules_quote_state *state) {
    size_t room = state->cap - 1u;
    if (state->truncated) {
        state->used = state->fit_used;
        if (room >= TEXT_RULES_DOTS_LEN && state->used <= room - TEXT_RULES_DOTS_LEN) {
            memcpy(state->out + state->used, "...", TEXT_RULES_DOTS_LEN);
            state->used += TEXT_RULES_DOTS_LEN;
        }
    }
    state->out[state->used] = '\0';
    return state->used;
}

static void text_rules_quote_loop(text_rules_span text, size_t start, size_t end, text_rules_quote_state *state) {
    size_t pos = start;
    while (pos < end) {
        text_rules_sign sign = {0};
        if (!text_rules_sign_at(text, pos, &sign) || sign.width > end - pos) {
            break;
        }
        if (sign.kind != TEXT_RULES_SIGN_UNSEEN && !text_rules_quote_append(state, text, pos, sign.width)) {
            break;
        }
        pos += sign.width;
    }
}

size_t text_rules_quote(text_rules_span text, text_rules_place place, char *out, size_t out_cap) {
    text_rules_quote_state state = {.out = out, .cap = out_cap};
    size_t end = 0;
    if (out == NULL || out_cap == 0) {
        return 0;
    }
    out[0] = '\0';
    if (!text_rules_quote_clamp(text, place, &end)) {
        return 0;
    }
    text_rules_quote_loop(text, place.offset, end, &state);
    return text_rules_quote_finish(&state);
}
