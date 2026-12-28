#include "apps/factory/loop/box/src/loopbox_parts.h"
#include "apps/factory/loop/read/looptext.h"

enum { LOOPBOX_LINE_SAID = 400 };

static bool loopbox_is_head(core_str_t line) {
    return line.len > 0 && line.ptr[0] != ' ' && core_str_find(line, core_str_from_cstr(": exit ")) != CORE_NPOS;
}

static bool loopbox_is_idle(core_str_t line) {
    return looptext_begins(line, "    note: ") || core_str_find(line, core_str_from_cstr(": exit 0 |")) != CORE_NPOS;
}

static bool loopbox_next_told(core_str_t *said, core_str_t *line, bool only_red) {
    while (looptext_line(said, line)) {
        if (line->len == 0) continue;
        if (only_red && loopbox_is_idle(*line)) continue;
        *line = looptext_cut_bytes(*line, LOOPBOX_LINE_SAID);
        return true;
    }
    return false;
}

static size_t loopbox_told_bytes(core_str_t said, bool only_red) {
    size_t bytes = 0;
    core_str_t line;
    while (loopbox_next_told(&said, &line, only_red)) bytes += line.len + 1u;
    return bytes;
}

static size_t loopbox_parts_of(core_str_t said, bool only_red) {
    size_t parts = 0;
    core_str_t line;
    while (loopbox_next_told(&said, &line, only_red)) parts += parts == 0 || loopbox_is_head(line) ? 1u : 0u;
    return parts;
}

static core_str_t loopbox_take_part(core_str_t *said, bool only_red) {
    const core_str_t whole = *said;
    core_str_t rest = *said;
    core_str_t line;
    bool begun = false;
    while (loopbox_next_told(&rest, &line, only_red)) {
        if (begun && loopbox_is_head(line)) {
            const size_t place = (size_t)(line.ptr - whole.ptr);
            *said = looptext_rest(whole, place);
            return looptext_head(whole, place);
        }
        begun = true;
    }
    *said = looptext_rest(whole, whole.len);
    return whole;
}

static void loopbox_put_line(core_buf_t *into, core_str_t line) {
    for (size_t place = 0; place < line.len; place++) {
        char letter = line.ptr[place];
        if (letter == '\0') letter = ' ';
        core_buf_put_char(into, letter);
    }
    core_buf_put_char(into, '\n');
}

static bool loopbox_has_line(core_str_t told, core_str_t wanted) {
    core_str_t line;
    while (looptext_line(&told, &line)) {
        if (core_str_eq(line, wanted)) return true;
    }
    return false;
}

static bool loopbox_names(core_str_t line, core_str_t told) {
    if (loopbox_is_head(line) || looptext_begins(line, "CHECKS RED:")) return true;
    return looptext_begins(line, "    FAIL ") && !loopbox_has_line(told, line);
}

static void loopbox_put_part(core_buf_t *into, core_str_t part, size_t room, bool only_red) {
    const size_t end = core_buf_len(into) + room;
    size_t left = loopbox_told_bytes(part, only_red);
    core_str_t line;
    while (loopbox_next_told(&part, &line, only_red)) {
        const size_t needs = loopbox_names(line, core_buf_str(into)) ? line.len + 1u : left;
        left -= line.len + 1u;
        if (core_buf_len(into) + needs <= end) loopbox_put_line(into, line);
    }
}

core_str_t loopbox_last_line(core_str_t said) {
    core_str_t line;
    core_str_t last = {NULL, 0};
    said = core_str_trim(said);
    while (looptext_line(&said, &line)) last = line;
    return last;
}

void loopbox_keep_said(loopbox *box, core_str_t said, bool only_red) {
    const core_str_t last = loopbox_last_line(said);
    core_str_t before = core_str_trim(said);
    size_t parts;
    size_t room;
    core_buf_t into;
    before = looptext_head(before, last.len < before.len ? before.len - last.len : 0);
    parts = loopbox_parts_of(before, only_red);
    room = sizeof box->said - 1u - loopbox_told_bytes(last, only_red);
    (void)core_buf_init(&into, box->said, sizeof box->said);
    for (; parts > 0; parts--) {
        const core_str_t part = loopbox_take_part(&before, only_red);
        loopbox_put_part(&into, part, (room - core_buf_len(&into)) / parts, only_red);
    }
    loopbox_put_part(&into, last, sizeof box->said - 1u - core_buf_len(&into), only_red);
}
