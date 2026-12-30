#include "lib/fmt/jutf8/jutf8.h"
#include "systems/house/knowhow/knowhow_pieces/src/knowhow_pieces_internal.h"

enum {
    KNOWHOW_CODE_TICK_BYTES = sizeof "`" - 1,
    KNOWHOW_CODE_BYTES_MIN = 1,
    KNOWHOW_LINK_MIDDLE_BYTES = sizeof "](" - 1,
    KNOWHOW_PAIR_BYTES = sizeof "**" - 1
};

typedef struct knowhow_plain_out {
    char *place;
    size_t room;
    size_t written;
    unsigned char next_byte;
    bool truncated;
    uint8_t reserved[6];
} knowhow_plain_out;

typedef struct knowhow_plain_link {
    size_t words_end;
    size_t addr_start;
    size_t addr_end;
    bool valid;
    uint8_t reserved[7];
} knowhow_plain_link;

typedef struct knowhow_plain_state {
    core_str_t source;
    size_t pos;
    size_t limit;
    size_t close_star;
    size_t close_under;
} knowhow_plain_state;

static bool knowhow_pieces_plain_emit(knowhow_plain_out *out, unsigned char byte) {
    if (out->written < out->room) {
        out->place[out->written] = (char)byte;
        out->written++;
        return true;
    }
    out->next_byte = byte;
    out->truncated = true;
    return false;
}

static size_t knowhow_pieces_plain_utf8_cut(const knowhow_plain_out *out) {
    if (!json_utf8_continues(out->next_byte)) {
        return out->room;
    }
    for (size_t back = 1; back < UTF8_MAX_LENGTH; back++) {
        if (out->room < back) {
            return out->room;
        }
        if (!json_utf8_continues((unsigned char)out->place[out->room - back])) {
            return out->room - back;
        }
    }
    return out->room;
}

static bool knowhow_pieces_plain_copy(core_str_t source, size_t start, size_t end, knowhow_plain_out *out) {
    for (size_t cursor = start; cursor < end; cursor++) {
        if (!knowhow_pieces_plain_emit(out, (unsigned char)source.ptr[cursor])) {
            return false;
        }
    }
    return true;
}

static size_t knowhow_pieces_plain_find_tick(core_str_t source, size_t start, size_t limit) {
    for (size_t cursor = start + KNOWHOW_CODE_TICK_BYTES + KNOWHOW_CODE_BYTES_MIN; cursor < limit; cursor++) {
        if (source.ptr[cursor] == '`') {
            return cursor;
        }
    }
    return source.len + 1;
}

static knowhow_plain_link knowhow_pieces_plain_link_result(size_t words_end, size_t addr_start, size_t addr_end) {
    knowhow_plain_link link = {0};
    link.words_end = words_end;
    link.addr_start = addr_start;
    link.addr_end = addr_end;
    link.valid = addr_end > addr_start;
    return link;
}

static knowhow_plain_link knowhow_pieces_plain_link_addr(core_str_t source, size_t words_end, size_t limit) {
    knowhow_plain_link empty = {0};
    if (words_end + KNOWHOW_LINK_MIDDLE_BYTES >= limit || source.ptr[words_end + 1] != '(') {
        return empty;
    }
    size_t addr_start = words_end + KNOWHOW_LINK_MIDDLE_BYTES;
    size_t cursor = addr_start;
    while (cursor < limit && !knowhow_pieces_is_blank((unsigned char)source.ptr[cursor])) {
        if (source.ptr[cursor] == ')') {
            return knowhow_pieces_plain_link_result(words_end, addr_start, cursor);
        }
        if (source.ptr[cursor] == '(') {
            return empty;
        }
        cursor++;
    }
    return empty;
}

static knowhow_plain_link knowhow_pieces_plain_link_at(core_str_t source, size_t start, size_t limit) {
    knowhow_plain_link link = {0};
    size_t cursor = start + 1;
    while (cursor < limit) {
        unsigned char byte = (unsigned char)source.ptr[cursor];
        if (byte == ']') {
            if (cursor == start + 1) {
                return link;
            }
            return knowhow_pieces_plain_link_addr(source, cursor, limit);
        }
        if (byte == '[' || byte == '\n') {
            return link;
        }
        cursor++;
    }
    return link;
}

static bool knowhow_pieces_plain_overlaps(size_t cursor, size_t other, size_t none) {
    if (other == none) {
        return false;
    }
    return cursor + 1 >= other && cursor <= other + 1;
}

static size_t knowhow_pieces_plain_skip_special(core_str_t source, size_t cursor, size_t limit, bool allow_link) {
    unsigned char byte = (unsigned char)source.ptr[cursor];
    if (byte == '`') {
        size_t close_tick = knowhow_pieces_plain_find_tick(source, cursor, limit);
        if (close_tick < limit) {
            return close_tick + 1;
        }
    }
    if (allow_link && byte == '[') {
        knowhow_plain_link link = knowhow_pieces_plain_link_at(source, cursor, limit);
        if (link.valid) {
            return link.addr_end + 1;
        }
    }
    return cursor;
}

static size_t knowhow_pieces_plain_find_pair(const knowhow_plain_state *state, unsigned char mark, bool allow_link) {
    size_t none = state->source.len + 1;
    size_t other = mark == '*' ? state->close_under : state->close_star;
    size_t cursor = state->pos + KNOWHOW_PAIR_BYTES;
    while (cursor + 1 < state->limit) {
        size_t skipped = knowhow_pieces_plain_skip_special(state->source, cursor, state->limit, allow_link);
        if (skipped > cursor) {
            cursor = skipped;
            continue;
        }
        unsigned char first = (unsigned char)state->source.ptr[cursor];
        unsigned char second = (unsigned char)state->source.ptr[cursor + 1];
        if (cursor > state->pos + KNOWHOW_PAIR_BYTES && first == mark && second == mark &&
            !knowhow_pieces_plain_overlaps(cursor, other, none)) {
            return cursor;
        }
        cursor++;
    }
    return none;
}

static bool knowhow_pieces_plain_pair_open(knowhow_plain_state *state, unsigned char mark, bool allow_link, knowhow_plain_out *out) {
    size_t close_pos = knowhow_pieces_plain_find_pair(state, mark, allow_link);
    state->pos += KNOWHOW_PAIR_BYTES;
    if (close_pos < state->limit) {
        if (mark == '*') {
            state->close_star = close_pos;
        } else {
            state->close_under = close_pos;
        }
        return true;
    }
    return knowhow_pieces_plain_emit(out, mark) && knowhow_pieces_plain_emit(out, mark);
}

static bool knowhow_pieces_plain_pair_step(knowhow_plain_state *state, unsigned char mark, bool allow_link, knowhow_plain_out *out) {
    size_t none = state->source.len + 1;
    size_t *slot = mark == '*' ? &state->close_star : &state->close_under;
    if (*slot == state->pos) {
        *slot = none;
        state->pos += KNOWHOW_PAIR_BYTES;
        return true;
    }
    if (*slot == none && state->pos + 1 < state->limit && (unsigned char)state->source.ptr[state->pos + 1] == mark) {
        return knowhow_pieces_plain_pair_open(state, mark, allow_link, out);
    }
    state->pos++;
    return knowhow_pieces_plain_emit(out, mark);
}

static bool knowhow_pieces_plain_tick_step(knowhow_plain_state *state, knowhow_plain_out *out) {
    size_t close_tick = knowhow_pieces_plain_find_tick(state->source, state->pos, state->limit);
    if (close_tick < state->limit) {
        size_t copy_start = state->pos + 1;
        state->pos = close_tick + 1;
        return knowhow_pieces_plain_copy(state->source, copy_start, close_tick, out);
    }
    state->pos++;
    return knowhow_pieces_plain_emit(out, '`');
}

static bool knowhow_pieces_plain_word_byte(knowhow_plain_state *state, unsigned char byte, knowhow_plain_out *out) {
    if (byte == '`') {
        return knowhow_pieces_plain_tick_step(state, out);
    }
    if (byte == '*' || byte == '_') {
        return knowhow_pieces_plain_pair_step(state, byte, false, out);
    }
    state->pos++;
    return knowhow_pieces_plain_emit(out, byte);
}

static bool knowhow_pieces_plain_words(core_str_t source, size_t start, size_t limit, knowhow_plain_out *out) {
    size_t none = source.len + 1;
    knowhow_plain_state state = {source, start, limit, none, none};
    while (state.pos < state.limit) {
        if (!knowhow_pieces_plain_word_byte(&state, (unsigned char)source.ptr[state.pos], out)) {
            return false;
        }
    }
    return true;
}

static bool knowhow_pieces_plain_emit_link(core_str_t source, size_t start, knowhow_plain_link link, knowhow_plain_out *out) {
    if (!knowhow_pieces_plain_words(source, start + 1, link.words_end, out)) {
        return false;
    }
    if (!knowhow_pieces_plain_emit(out, ' ') || !knowhow_pieces_plain_emit(out, '(')) {
        return false;
    }
    if (!knowhow_pieces_plain_copy(source, link.addr_start, link.addr_end, out)) {
        return false;
    }
    return knowhow_pieces_plain_emit(out, ')');
}

static bool knowhow_pieces_plain_try_link(knowhow_plain_state *state, knowhow_plain_out *out, bool *handled) {
    knowhow_plain_link link = knowhow_pieces_plain_link_at(state->source, state->pos, state->limit);
    if (!link.valid) {
        *handled = false;
        return true;
    }
    *handled = true;
    size_t link_start = state->pos;
    state->pos = link.addr_end + 1;
    return knowhow_pieces_plain_emit_link(state->source, link_start, link, out);
}

static bool knowhow_pieces_plain_literal(knowhow_plain_state *state, unsigned char byte, knowhow_plain_out *out) {
    if (byte == '\r' && state->pos + 1 < state->limit && state->source.ptr[state->pos + 1] == '\n') {
        state->pos++;
        return true;
    }
    state->pos++;
    return knowhow_pieces_plain_emit(out, byte);
}

static bool knowhow_pieces_plain_top_byte(knowhow_plain_state *state, unsigned char byte, knowhow_plain_out *out) {
    if (byte == '`') {
        return knowhow_pieces_plain_tick_step(state, out);
    }
    if (byte == '*' || byte == '_') {
        return knowhow_pieces_plain_pair_step(state, byte, true, out);
    }
    if (byte == '[') {
        bool handled = false;
        bool result = knowhow_pieces_plain_try_link(state, out, &handled);
        if (handled) {
            return result;
        }
    }
    return knowhow_pieces_plain_literal(state, byte, out);
}

size_t knowhow_pieces_plain(core_str_t source, char *place, size_t room) {
    if (source.len == 0 || source.len > KNOWHOW_PIECE_BYTES_MAX || source.ptr == NULL) {
        return 0;
    }
    if (room == 0 || place == NULL) {
        return 0;
    }
    size_t none = source.len + 1;
    knowhow_plain_state state = {source, 0, source.len, none, none};
    knowhow_plain_out out = {.place = place, .room = room};
    while (state.pos < state.limit) {
        if (!knowhow_pieces_plain_top_byte(&state, (unsigned char)source.ptr[state.pos], &out)) {
            break;
        }
    }
    return out.truncated ? knowhow_pieces_plain_utf8_cut(&out) : out.written;
}
