#include "lib/base/core/units.h"
#include "lib/fmt/jutf8/jutf8.h"
#include "systems/house/knowhow/knowhow_pieces/src/knowhow_pieces_internal.h"

enum {
    KNOWHOW_LINE_END = 0,
    KNOWHOW_LINE_BLANK = 1,
    KNOWHOW_LINE_SKIP = 2,
    KNOWHOW_LINE_TEXT = 3,
    KNOWHOW_LINE_PIECE = 4
};

enum {
    KNOWHOW_HEADING_LEVEL_MAX = 6,
    KNOWHOW_RULE_DASHES_MIN = 3,
    KNOWHOW_POINT_DIGITS_MAX = 4,
    KNOWHOW_POINT_NUMBER_MAX = 9999,
    KNOWHOW_POINT_DOT_BYTES = sizeof ". " - 1,
    KNOWHOW_POINT_MARK_BYTES = sizeof "- " - 1
};

typedef struct knowhow_line_info {
    size_t start;
    size_t next;
    uint16_t number;
    uint8_t state;
    uint8_t kind;
    uint8_t reserved[4];
} knowhow_line_info;

bool knowhow_pieces_is_blank(unsigned char byte) {
    return byte == ' ' || byte == '\t' || byte == '\r' || byte == '\n';
}

bool knowhow_pieces_is_line_blank(unsigned char byte) {
    return byte == ' ' || byte == '\t' || byte == '\r';
}

size_t knowhow_pieces_skip_blanks(core_str_t text, size_t start) {
    size_t cursor = start;
    while (cursor < text.len && knowhow_pieces_is_blank((unsigned char)text.ptr[cursor])) {
        cursor++;
    }
    return cursor;
}

static size_t knowhow_pieces_skip_line_blanks(core_str_t text, size_t start) {
    size_t cursor = start;
    while (cursor < text.len && knowhow_pieces_is_line_blank((unsigned char)text.ptr[cursor])) {
        cursor++;
    }
    return cursor;
}

static size_t knowhow_pieces_skip_line(core_str_t text, size_t start) {
    size_t cursor = start;
    while (cursor < text.len && text.ptr[cursor] != '\n') {
        cursor++;
    }
    if (cursor < text.len) {
        return cursor + 1;
    }
    return cursor;
}

static knowhow_line_info knowhow_pieces_finish_marker(core_str_t body, size_t after, uint8_t kind, uint16_t number) {
    knowhow_line_info info = {0};
    size_t cursor = knowhow_pieces_skip_line_blanks(body, after);
    if (cursor >= body.len || body.ptr[cursor] == '\n') {
        info.state = KNOWHOW_LINE_SKIP;
        info.next = knowhow_pieces_skip_line(body, cursor);
        return info;
    }
    info.state = KNOWHOW_LINE_PIECE;
    info.kind = kind;
    info.number = number;
    info.start = cursor;
    return info;
}

static knowhow_line_info knowhow_pieces_try_heading(core_str_t body, size_t start) {
    knowhow_line_info info = {.start = start, .state = KNOWHOW_LINE_TEXT};
    size_t count = 0;
    while (start + count < body.len && count <= KNOWHOW_HEADING_LEVEL_MAX && body.ptr[start + count] == '#') {
        count++;
    }
    if (count < 1 || count > KNOWHOW_HEADING_LEVEL_MAX || start + count >= body.len) {
        return info;
    }
    if (body.ptr[start + count] != ' ') {
        return info;
    }
    return knowhow_pieces_finish_marker(body, start + count + 1, KNOWHOW_PIECE_HEADING, 0);
}

static knowhow_line_info knowhow_pieces_try_rule(core_str_t body, size_t start) {
    knowhow_line_info info = {.start = start, .state = KNOWHOW_LINE_TEXT};
    size_t cursor = start;
    while (cursor < body.len && body.ptr[cursor] == '-') {
        cursor++;
    }
    if (cursor - start < KNOWHOW_RULE_DASHES_MIN) {
        return info;
    }
    size_t after = knowhow_pieces_skip_line_blanks(body, cursor);
    if (after >= body.len || body.ptr[after] == '\n') {
        info.state = KNOWHOW_LINE_SKIP;
        info.next = knowhow_pieces_skip_line(body, after);
    }
    return info;
}

static size_t knowhow_pieces_read_digits(core_str_t body, size_t start, uint32_t *out_value) {
    size_t digits = 0;
    uint32_t value = 0;
    while (start + digits < body.len && digits <= KNOWHOW_POINT_DIGITS_MAX) {
        unsigned char byte = (unsigned char)body.ptr[start + digits];
        if (byte < '0' || byte > '9') {
            break;
        }
        value = value * CORE_DECIMAL_BASE + (uint32_t)(byte - '0');
        digits++;
    }
    *out_value = value;
    return digits;
}

static knowhow_line_info knowhow_pieces_try_numbered(core_str_t body, size_t start) {
    knowhow_line_info info = {.start = start, .state = KNOWHOW_LINE_TEXT};
    uint32_t value = 0;
    size_t digits = knowhow_pieces_read_digits(body, start, &value);
    if (digits < 1 || digits > KNOWHOW_POINT_DIGITS_MAX || start + digits + 1 >= body.len) {
        return info;
    }
    if (body.ptr[start + digits] != '.' || body.ptr[start + digits + 1] != ' ') {
        return info;
    }
    if (value > KNOWHOW_POINT_NUMBER_MAX || value > UINT16_MAX) {
        return info;
    }
    return knowhow_pieces_finish_marker(body, start + digits + KNOWHOW_POINT_DOT_BYTES, KNOWHOW_PIECE_POINT, value & UINT16_MAX);
}

static knowhow_line_info knowhow_pieces_try_dash(core_str_t body, size_t start) {
    if (start + 1 < body.len && body.ptr[start + 1] == ' ') {
        return knowhow_pieces_finish_marker(body, start + KNOWHOW_POINT_MARK_BYTES, KNOWHOW_PIECE_POINT, 0);
    }
    return knowhow_pieces_try_rule(body, start);
}

static knowhow_line_info knowhow_pieces_classify_token(core_str_t body, size_t cursor) {
    unsigned char byte = (unsigned char)body.ptr[cursor];
    if (byte == '#') {
        return knowhow_pieces_try_heading(body, cursor);
    }
    if (byte == '-') {
        return knowhow_pieces_try_dash(body, cursor);
    }
    if ((byte == '*' || byte == '+') && cursor + 1 < body.len && body.ptr[cursor + 1] == ' ') {
        return knowhow_pieces_finish_marker(body, cursor + KNOWHOW_POINT_MARK_BYTES, KNOWHOW_PIECE_POINT, 0);
    }
    if (byte >= '0' && byte <= '9') {
        return knowhow_pieces_try_numbered(body, cursor);
    }
    return (knowhow_line_info){.start = cursor, .state = KNOWHOW_LINE_TEXT};
}

static knowhow_line_info knowhow_pieces_classify_body(core_str_t body, size_t offset) {
    knowhow_line_info info = {0};
    if (offset >= body.len) {
        info.state = KNOWHOW_LINE_END;
        return info;
    }
    size_t cursor = knowhow_pieces_skip_line_blanks(body, offset);
    if (cursor >= body.len) {
        info.state = KNOWHOW_LINE_END;
        return info;
    }
    if (body.ptr[cursor] == '\n') {
        info.state = KNOWHOW_LINE_BLANK;
        info.next = cursor + 1;
        return info;
    }
    return knowhow_pieces_classify_token(body, cursor);
}

static size_t knowhow_pieces_find_sentence(core_str_t text, size_t start, size_t limit) {
    for (size_t index = limit; index > start; index--) {
        size_t pos = index - 1;
        unsigned char byte = (unsigned char)text.ptr[pos];
        if (byte == '.' || byte == '!' || byte == '?') {
            if (knowhow_pieces_is_blank((unsigned char)text.ptr[pos + 1])) {
                return pos + 1;
            }
        }
    }
    return 0;
}

static size_t knowhow_pieces_find_blank_cut(core_str_t text, size_t start, size_t limit) {
    for (size_t index = limit; index > start; index--) {
        if (knowhow_pieces_is_blank((unsigned char)text.ptr[index])) {
            size_t end = index;
            while (end > start && knowhow_pieces_is_blank((unsigned char)text.ptr[end - 1])) {
                end--;
            }
            return end;
        }
    }
    return 0;
}

static size_t knowhow_pieces_utf8_cut(const char *data, size_t start, size_t limit) {
    for (size_t back = 0; back < UTF8_MAX_LENGTH; back++) {
        if (limit - start <= back) {
            return limit;
        }
        if (!json_utf8_continues((unsigned char)data[limit - back])) {
            return limit - back;
        }
    }
    return limit;
}

static size_t knowhow_pieces_cut_at(core_str_t text, size_t start) {
    size_t limit = start + KNOWHOW_PIECE_BYTES_MAX;
    size_t cut = knowhow_pieces_find_sentence(text, start, limit);
    if (cut > 0) {
        return cut;
    }
    cut = knowhow_pieces_find_blank_cut(text, start, limit);
    if (cut > 0) {
        return cut;
    }
    return knowhow_pieces_utf8_cut(text.ptr, start, limit);
}

static size_t knowhow_pieces_on_newline(const knowhow_pieces *walk, core_str_t text, size_t pos, bool *stop) {
    if (walk->pending_kind != KNOWHOW_PIECE_TEXT) {
        *stop = true;
        return pos + 1;
    }
    knowhow_line_info next = knowhow_pieces_classify_body(text, pos + 1);
    if (next.state != KNOWHOW_LINE_TEXT) {
        *stop = true;
        return pos + 1;
    }
    return next.start;
}

static bool knowhow_pieces_scan_step(const knowhow_pieces *walk, unsigned char byte, size_t cursor, size_t *last_end) {
    if (!knowhow_pieces_is_blank(byte)) {
        if (cursor - walk->pending_start >= KNOWHOW_PIECE_BYTES_MAX) {
            return true;
        }
        *last_end = cursor + 1;
    }
    return false;
}

static bool knowhow_pieces_scan_end(knowhow_pieces *walk, core_str_t text, size_t *out_end) {
    size_t cursor = walk->pending_start;
    size_t last_end = cursor;
    bool stop = false;
    while (cursor < text.len && !stop) {
        unsigned char byte = (unsigned char)text.ptr[cursor];
        if (byte == '\n') {
            cursor = knowhow_pieces_on_newline(walk, text, cursor, &stop);
            continue;
        }
        if (knowhow_pieces_scan_step(walk, byte, cursor, &last_end)) {
            return true;
        }
        cursor++;
    }
    *out_end = last_end;
    walk->offset = cursor;
    return false;
}

static bool knowhow_pieces_begin_step(knowhow_pieces *walk) {
    size_t cursor = knowhow_pieces_skip_blanks(walk->steps, walk->offset);
    if (cursor >= walk->steps.len) {
        walk->in_body = true;
        walk->offset = 0;
        return false;
    }
    walk->step_number++;
    walk->pending_kind = KNOWHOW_PIECE_STEP;
    walk->pending_number = walk->step_number;
    walk->pending_start = cursor;
    walk->pending = true;
    walk->continued = false;
    return true;
}

static bool knowhow_pieces_begin_body(knowhow_pieces *walk) {
    knowhow_line_info info = knowhow_pieces_classify_body(walk->body, walk->offset);
    if (info.state == KNOWHOW_LINE_END) {
        walk->done = true;
        return false;
    }
    if (info.state == KNOWHOW_LINE_BLANK || info.state == KNOWHOW_LINE_SKIP) {
        walk->offset = info.next;
        return false;
    }
    walk->pending_kind = info.state == KNOWHOW_LINE_TEXT ? KNOWHOW_PIECE_TEXT : info.kind;
    walk->pending_number = info.number;
    walk->pending_start = info.start;
    walk->pending = true;
    walk->continued = false;
    return true;
}

static bool knowhow_pieces_begin_next(knowhow_pieces *walk) {
    while (!walk->done) {
        if (!walk->in_body) {
            if (knowhow_pieces_begin_step(walk)) {
                return true;
            }
            continue;
        }
        if (knowhow_pieces_begin_body(walk)) {
            return true;
        }
    }
    return false;
}

static void knowhow_pieces_fill(knowhow_piece *piece, const knowhow_pieces *walk, size_t start, size_t end) {
    size_t length = end - start;
    if (start > KNOWHOW_PIECES_TEXT_MAX || length > KNOWHOW_PIECE_BYTES_MAX) {
        return;
    }
    if (start > UINT32_MAX || length > UINT16_MAX) {
        return;
    }
    knowhow_piece filled = {0};
    filled.start = start & UINT32_MAX;
    filled.bytes = length & UINT16_MAX;
    filled.number = walk->pending_number;
    filled.kind = walk->pending_kind;
    filled.continued = walk->continued;
    *piece = filled;
}

static bool knowhow_pieces_text_bad(core_str_t text) {
    return text.len > KNOWHOW_PIECES_TEXT_MAX || (text.len > 0 && text.ptr == NULL);
}

void knowhow_pieces_open(knowhow_pieces *walk, core_str_t steps, core_str_t body) {
    if (walk == NULL) {
        return;
    }
    knowhow_pieces fresh = {0};
    fresh.steps = steps;
    fresh.body = body;
    if (knowhow_pieces_text_bad(steps) || knowhow_pieces_text_bad(body)) {
        fresh.done = true;
        fresh.cut = true;
        *walk = fresh;
        return;
    }
    fresh.in_body = steps.len == 0;
    *walk = fresh;
}

static void knowhow_pieces_emit_current(knowhow_pieces *walk, knowhow_piece *piece) {
    core_str_t text = walk->pending_kind == KNOWHOW_PIECE_STEP ? walk->steps : walk->body;
    size_t start = walk->pending_start;
    size_t end = start;
    bool over = knowhow_pieces_scan_end(walk, text, &end);
    if (over) {
        end = knowhow_pieces_cut_at(text, start);
        walk->pending_start = knowhow_pieces_skip_blanks(text, end);
        knowhow_pieces_fill(piece, walk, start, end);
        walk->continued = true;
    } else {
        knowhow_pieces_fill(piece, walk, start, end);
        walk->pending = false;
    }
    walk->emitted++;
}

bool knowhow_pieces_next(knowhow_pieces *walk, knowhow_piece *piece) {
    if (walk == NULL || piece == NULL || walk->done) {
        return false;
    }
    if (!walk->pending && !knowhow_pieces_begin_next(walk)) {
        return false;
    }
    if (walk->emitted >= KNOWHOW_PIECES_MAX) {
        walk->done = true;
        walk->cut = true;
        return false;
    }
    knowhow_pieces_emit_current(walk, piece);
    return true;
}

bool knowhow_pieces_cut(const knowhow_pieces *walk) {
    if (walk == NULL) {
        return false;
    }
    return walk->cut;
}
