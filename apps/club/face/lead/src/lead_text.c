#include "apps/club/face/lead/src/lead_internal.h"

#include <string.h>

#include "lib/fmt/jutf8/jutf8.h"

enum {
    LEAD_UTF8_WINDOW = 4,
    LEAD_EMOJI_BACK = 8,
    LEAD_EMOJI_WINDOW = 16,
    LEAD_ASCII_SPACE = 0x20,
    LEAD_ASCII_DELETE = 0x7F,
    LEAD_LEAD_MASK = 0x7F,
    LEAD_CONT_BITS = 6,
    LEAD_CONT_MASK = 0x3F,
    LEAD_ZWJ_CODE = 0x200D,
    LEAD_VS16_CODE = 0xFE0F,
    LEAD_KEYCAP_CODE = 0x20E3,
    LEAD_SKIN_FIRST = 0x1F3FB,
    LEAD_SKIN_LAST = 0x1F3FF,
    LEAD_FLAG_FIRST = 0x1F1E6,
    LEAD_FLAG_LAST = 0x1F1FF,
    LEAD_TAG_FIRST = 0xE0020,
    LEAD_TAG_LAST = 0xE007F
};

typedef struct lead_range {
    uint32_t first;
    uint32_t last;
} lead_range;

typedef struct lead_clean_state {
    core_buf_t *target;
    size_t start_len;
    size_t cut_len;
    size_t room;
    uint32_t prev_code;
    bool pending_space;
    bool flag_odd;
    bool truncated;
    uint8_t reserved;
} lead_clean_state;

static const char lead_text_ellipsis[] = "\xE2\x80\xA6";

static size_t lead_text_read_window(core_str_t text, size_t place, unsigned char window[LEAD_UTF8_WINDOW]) {
    size_t left = text.len - place;
    size_t take = left < LEAD_UTF8_WINDOW ? left : LEAD_UTF8_WINDOW;
    if (take > 0) memcpy(window, text.ptr + place, take);
    return take;
}

bool lead_text_valid_utf8(core_str_t text) {
    unsigned char window[LEAD_UTF8_WINDOW];
    size_t place = 0;
    if (text.len == 0) return true;
    if (text.ptr == NULL) return false;
    while (place < text.len) {
        size_t take = lead_text_read_window(text, place, window);
        size_t step = json_utf8_seq_len(window, take);
        if (step == 0) return false;
        place += step;
    }
    return true;
}

bool lead_text_in_emoji(core_str_t text, size_t place) {
    unsigned char window[LEAD_EMOJI_WINDOW];
    size_t back = place < LEAD_EMOJI_BACK ? place : LEAD_EMOJI_BACK;
    size_t start = place - back;
    size_t left = text.len - start;
    size_t take = left < LEAD_EMOJI_WINDOW ? left : LEAD_EMOJI_WINDOW;
    memcpy(window, text.ptr + start, take);
    return json_utf8_in_emoji(window, take, back);
}

static uint32_t lead_text_code_point(const unsigned char bytes[LEAD_UTF8_WINDOW], size_t size) {
    uint32_t value = 0;
    if (size == 1) return (uint32_t)bytes[0];
    value = (uint32_t)(bytes[0] & (LEAD_LEAD_MASK >> size));
    for (size_t step = 1; step < size; step++) {
        value = (value << LEAD_CONT_BITS) | (uint32_t)(bytes[step] & LEAD_CONT_MASK);
    }
    return value;
}

static bool lead_text_is_space(core_str_t text, size_t place, const unsigned char bytes[LEAD_UTF8_WINDOW], size_t size) {
    if (size == 1) return bytes[0] <= LEAD_ASCII_SPACE || bytes[0] == LEAD_ASCII_DELETE;
    if (!json_utf8_hidden(bytes, size)) return false;
    return !lead_text_in_emoji(text, place);
}

static bool lead_text_in_range(uint32_t code, uint32_t first, uint32_t last) {
    return code >= first && code <= last;
}

static const lead_range lead_text_comb_ranges[] = {
    {0x0300u, 0x036Fu},
    {0x1AB0u, 0x1AFFu},
    {0x1DC0u, 0x1DFFu},
    {0x20D0u, 0x20FFu},
    {0xFE20u, 0xFE2Fu}
};

static bool lead_text_is_combining(uint32_t code) {
    size_t count = sizeof lead_text_comb_ranges / sizeof lead_text_comb_ranges[0];
    for (size_t index = 0; index < count; index++) {
        if (lead_text_in_range(code, lead_text_comb_ranges[index].first, lead_text_comb_ranges[index].last)) {
            return true;
        }
    }
    return false;
}

static bool lead_text_is_modifier(uint32_t code) {
    if (code == LEAD_ZWJ_CODE || code == LEAD_VS16_CODE || code == LEAD_KEYCAP_CODE) return true;
    if (lead_text_in_range(code, LEAD_SKIN_FIRST, LEAD_SKIN_LAST)) return true;
    if (lead_text_in_range(code, LEAD_TAG_FIRST, LEAD_TAG_LAST)) return true;
    return lead_text_is_combining(code);
}

static bool lead_text_joins(const lead_clean_state *state, uint32_t code) {
    if (state->pending_space || state->prev_code == 0) return false;
    if (state->prev_code == LEAD_ZWJ_CODE || lead_text_is_modifier(code)) return true;
    return state->flag_odd && lead_text_in_range(code, LEAD_FLAG_FIRST, LEAD_FLAG_LAST);
}

static bool lead_text_next_flag(const lead_clean_state *state, uint32_t code) {
    if (!lead_text_in_range(code, LEAD_FLAG_FIRST, LEAD_FLAG_LAST)) return false;
    if (state->pending_space || state->prev_code == 0) return true;
    return !state->flag_odd;
}

static void lead_text_step_visible(lead_clean_state *state, const unsigned char bytes[LEAD_UTF8_WINDOW], size_t size) {
    uint32_t code = lead_text_code_point(bytes, size);
    size_t written = core_buf_len(state->target) - state->start_len;
    bool add_space = state->pending_space && written > 0;
    size_t need = size + (add_space ? 1u : 0u);
    size_t limit = state->room >= LEAD_ELLIPSIS_BYTES ? state->room - LEAD_ELLIPSIS_BYTES : 0;
    if (!lead_text_joins(state, code) && written <= limit) state->cut_len = written;
    if (need > state->room - written) {
        state->truncated = true;
        return;
    }
    if (add_space) core_buf_put_char(state->target, ' ');
    core_buf_put(state->target, bytes, size);
    state->flag_odd = lead_text_next_flag(state, code);
    state->prev_code = code;
    state->pending_space = false;
}

void lead_text_put_clean(core_buf_t *target, core_str_t source, size_t room) {
    unsigned char window[LEAD_UTF8_WINDOW];
    lead_clean_state state = {.target = target, .start_len = core_buf_len(target), .room = room};
    size_t place = 0;
    if (room == 0 || source.len == 0) return;
    while (place < source.len && !state.truncated) {
        size_t take = lead_text_read_window(source, place, window);
        size_t step = json_utf8_seq_len(window, take);
        if (step == 0) break;
        if (lead_text_is_space(source, place, window, step)) state.pending_space = true;
        else lead_text_step_visible(&state, window, step);
        place += step;
    }
    if (state.truncated && room >= LEAD_ELLIPSIS_BYTES) {
        core_buf_truncate(target, state.start_len + state.cut_len);
        core_buf_put(target, lead_text_ellipsis, LEAD_ELLIPSIS_BYTES);
    }
}

core_str_t lead_text_clean_into(core_str_t source, char *storage, size_t capacity) {
    core_buf_t buffer;
    if (!core_buf_init(&buffer, storage, capacity) || capacity == 0) return (core_str_t){NULL, 0};
    lead_text_put_clean(&buffer, source, capacity - 1u);
    return core_buf_str(&buffer);
}
