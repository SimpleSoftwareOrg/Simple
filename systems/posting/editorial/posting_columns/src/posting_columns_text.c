#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/fmt/jutf8/jutf8.h"
#include "systems/posting/editorial/posting_columns/src/posting_columns_internal.h"

enum {
    POSTING_COLUMNS_CONTROL_LAST = 0x1F,
    POSTING_COLUMNS_SPACE_BYTE = 0x20,
    POSTING_COLUMNS_DELETE_BYTE = 0x7F,
    POSTING_COLUMNS_ASCII_CASE = 0x20,
    POSTING_COLUMNS_CONT_MASK = 0xC0,
    POSTING_COLUMNS_CONT_VALUE = 0x80,
    POSTING_COLUMNS_ELLIPSIS_BYTES = 3,
    POSTING_COLUMNS_FALLBACK_ROOM = 16
};

typedef struct posting_columns_channel_state {
    char *place;
    size_t limit;
    size_t used;
    bool pending;
    uint8_t reserved[7];
} posting_columns_channel_state;

typedef struct posting_columns_begin_state {
    char *place;
    size_t room;
    size_t used;
    size_t letters;
    size_t last_space;
    bool pending_space;
    bool has_space;
    bool more;
    uint8_t reserved[5];
} posting_columns_begin_state;

static const unsigned char posting_columns_ellipsis[POSTING_COLUMNS_ELLIPSIS_BYTES] = {0xE2u, 0x80u, 0xA6u};

static bool posting_columns_is_channel_sep(unsigned char byte) {
    if (byte == '_' || byte == '-' || byte == POSTING_COLUMNS_SPACE_BYTE) {
        return true;
    }
    return byte <= POSTING_COLUMNS_CONTROL_LAST || byte == POSTING_COLUMNS_DELETE_BYTE;
}

static bool posting_columns_is_text_space(unsigned char byte) {
    return byte <= POSTING_COLUMNS_SPACE_BYTE || byte == POSTING_COLUMNS_DELETE_BYTE;
}

static size_t posting_columns_utf8_len(core_str_t text, size_t offset, unsigned char chunk[UTF8_MAX_LENGTH]) {
    size_t left = text.len - offset;
    size_t take = left > UTF8_MAX_LENGTH ? UTF8_MAX_LENGTH : left;
    memcpy(chunk, text.ptr + offset, take);
    return json_utf8_seq_len(chunk, take);
}

static core_str_t posting_columns_channel_fallback(uint8_t channel, char *place, size_t limit) {
    char temp[POSTING_COLUMNS_FALLBACK_ROOM];
    core_buf_t buffer;
    core_str_t built = {NULL, 0};
    if (!core_buf_init(&buffer, temp, sizeof temp)) {
        return (core_str_t){NULL, 0};
    }
    core_buf_put_str(&buffer, core_str_from_cstr("Channel "));
    core_buf_put_u64(&buffer, channel);
    built = core_buf_str(&buffer);
    if (built.len > limit) {
        return (core_str_t){NULL, 0};
    }
    memcpy(place, built.ptr, built.len);
    return (core_str_t){place, built.len};
}

static void posting_columns_channel_upper(char *place, size_t used) {
    unsigned char first = 0;
    if (used == 0u) {
        return;
    }
    memcpy(&first, place, 1u);
    if (first >= 'a' && first <= 'z') {
        first -= POSTING_COLUMNS_ASCII_CASE;
        memcpy(place, &first, 1u);
    }
}

static bool posting_columns_channel_emit(posting_columns_channel_state *state,
                                         const unsigned char *chunk, size_t width) {
    size_t gap = state->pending ? 1u : 0u;
    if (width > state->limit || state->used + gap > state->limit - width) {
        return false;
    }
    if (state->pending) {
        state->place[state->used] = ' ';
        state->used += 1u;
        state->pending = false;
    }
    memcpy(state->place + state->used, chunk, width);
    state->used += width;
    return true;
}

static size_t posting_columns_channel_scan(core_str_t name, char *place, size_t limit) {
    posting_columns_channel_state state = {.place = place, .limit = limit};
    unsigned char chunk[UTF8_MAX_LENGTH];
    size_t offset = 0;
    while (offset < name.len) {
        size_t seq = posting_columns_utf8_len(name, offset, chunk);
        size_t width = seq > 0u ? seq : 1u;
        if (posting_columns_is_channel_sep(chunk[0])) {
            state.pending = state.used > 0u;
        } else if (!posting_columns_channel_emit(&state, chunk, width)) {
            break;
        }
        offset += width;
    }
    return state.used;
}

core_str_t posting_columns_channel_words(core_str_t name, uint8_t channel, char *place, size_t room) {
    size_t limit = room > POSTING_COLUMNS_CHANNEL_BYTES ? POSTING_COLUMNS_CHANNEL_BYTES : room;
    size_t used = 0;
    if (place == NULL || room == 0u) {
        return (core_str_t){NULL, 0};
    }
    if (name.ptr != NULL && name.len > 0u) {
        used = posting_columns_channel_scan(name, place, limit);
    }
    if (used == 0u) {
        return posting_columns_channel_fallback(channel, place, limit);
    }
    posting_columns_channel_upper(place, used);
    return (core_str_t){place, used};
}

static bool posting_columns_begin_fits(posting_columns_begin_state *state, size_t width) {
    size_t gap = state->pending_space ? 1u : 0u;
    if (state->letters + gap + 1u > POSTING_COLUMNS_BEGINNING_LETTERS) {
        if (state->pending_space && state->letters + 1u == POSTING_COLUMNS_BEGINNING_LETTERS) {
            state->last_space = state->used;
            state->has_space = true;
        }
        state->more = true;
        return false;
    }
    if (width > state->room || state->used + gap > state->room - width) {
        if (state->pending_space) {
            state->last_space = state->used;
            state->has_space = true;
        }
        state->more = true;
        return false;
    }
    return true;
}

static bool posting_columns_begin_emit(posting_columns_begin_state *state, const unsigned char *chunk, size_t width) {
    if (!posting_columns_begin_fits(state, width)) {
        return false;
    }
    if (state->pending_space) {
        state->place[state->used] = ' ';
        state->last_space = state->used;
        state->has_space = true;
        state->used += 1u;
        state->letters += 1u;
        state->pending_space = false;
    }
    memcpy(state->place + state->used, chunk, width);
    state->used += width;
    state->letters += 1u;
    return true;
}

static void posting_columns_begin_scan(core_str_t text, posting_columns_begin_state *state) {
    unsigned char chunk[UTF8_MAX_LENGTH];
    size_t offset = 0;
    while (offset < text.len) {
        size_t seq = posting_columns_utf8_len(text, offset, chunk);
        if (seq == 0u) {
            offset += 1u;
        } else if (posting_columns_is_text_space(chunk[0])) {
            state->pending_space = state->letters > 0u;
            offset += 1u;
        } else if (!posting_columns_begin_emit(state, chunk, seq)) {
            break;
        } else {
            offset += seq;
        }
    }
}

static size_t posting_columns_begin_back(const char *place, size_t used) {
    size_t limit = used;
    unsigned char byte = 0;
    while (limit > 0u) {
        limit -= 1u;
        memcpy(&byte, place + limit, 1u);
        if ((byte & POSTING_COLUMNS_CONT_MASK) != POSTING_COLUMNS_CONT_VALUE) {
            break;
        }
    }
    return limit;
}

static core_str_t posting_columns_begin_finish(posting_columns_begin_state *state) {
    size_t cut = state->used;
    if (state->used == 0u) {
        return (core_str_t){NULL, 0};
    }
    if (!state->more) {
        return (core_str_t){state->place, state->used};
    }
    if (state->has_space && state->last_space + POSTING_COLUMNS_ELLIPSIS_BYTES <= state->room) {
        cut = state->last_space;
    } else if (state->room < POSTING_COLUMNS_ELLIPSIS_BYTES) {
        return (core_str_t){state->place, cut};
    } else {
        while (cut > 0u && cut + POSTING_COLUMNS_ELLIPSIS_BYTES > state->room) {
            cut = posting_columns_begin_back(state->place, cut);
        }
    }
    memcpy(state->place + cut, posting_columns_ellipsis, POSTING_COLUMNS_ELLIPSIS_BYTES);
    return (core_str_t){state->place, cut + POSTING_COLUMNS_ELLIPSIS_BYTES};
}

core_str_t posting_columns_beginning(core_str_t text, char *place, size_t room) {
    posting_columns_begin_state state = {.place = place, .room = room};
    if (place == NULL || room == 0u || text.ptr == NULL || text.len == 0u) {
        return (core_str_t){NULL, 0};
    }
    posting_columns_begin_scan(text, &state);
    return posting_columns_begin_finish(&state);
}
