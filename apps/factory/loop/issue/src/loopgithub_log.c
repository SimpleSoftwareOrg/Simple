#include "apps/factory/loop/issue/loopgithub.h"
#include "apps/factory/loop/read/looptext.h"

enum { LOOPGITHUB_LINE_BYTES = 300, LOOPGITHUB_STAMP_BYTES = 20, LOOPGITHUB_FRAME_BYTES = 3, LOOPGITHUB_ESCAPE = 0x1b, LOOPGITHUB_LAST = 0x7e };

static core_str_t loopgithub_after_stamp(core_str_t line) {
    core_str_t before;
    core_str_t after;
    if (core_str_split_once(line, core_str_from_cstr("\t"), &before, &after)) line = after;
    if (core_str_split_once(line, core_str_from_cstr("\t"), &before, &after)) line = after;
    if (!core_str_split_once(line, core_str_from_cstr(" "), &before, &after)) return line;
    return before.len >= LOOPGITHUB_STAMP_BYTES && before.ptr[before.len - 1u] == 'Z' ? after : line;
}

static bool loopgithub_ends_colour(char letter) {
    return looptext_between(letter, 'a', 'z') || looptext_between(letter, 'A', 'Z');
}

static void loopgithub_clean(core_str_t line, core_buf_t *into) {
    const bool whole = looptext_whole(line);
    bool escape = false;
    if (whole) line = looptext_cut_bytes(line, LOOPGITHUB_LINE_BYTES);
    for (size_t index = 0; index < line.len && index < LOOPGITHUB_LINE_BYTES; index++) {
        const unsigned char byte = (unsigned char)line.ptr[index];
        const bool plain = byte >= ' ' && (byte <= LOOPGITHUB_LAST || (whole && byte > LOOPGITHUB_LAST + 1));
        if (byte == LOOPGITHUB_ESCAPE) escape = true;
        else if (escape) escape = !loopgithub_ends_colour(line.ptr[index]);
        else if (plain) core_buf_put_char(into, line.ptr[index]);
        else core_buf_put_char(into, ' ');
    }
}

static bool loopgithub_is_said(core_str_t line) {
    return line.len > 0 && !looptext_begins(line, "##[group]") && !looptext_begins(line, "##[endgroup]");
}

static bool loopgithub_next_line(core_str_t *log, core_buf_t *into) {
    core_str_t line;
    while (looptext_line(log, &line)) {
        core_buf_truncate(into, 0);
        loopgithub_clean(loopgithub_after_stamp(line), into);
        if (loopgithub_is_said(core_str_trim(core_buf_str(into)))) return true;
    }
    return false;
}

void loopgithub_put_log(core_str_t log, size_t most, core_buf_t *into) {
    char text[LOOPGITHUB_LINE_BYTES + 1];
    core_buf_t line;
    core_str_t rest = log;
    size_t left = 0;
    (void)core_buf_init(&line, text, sizeof text);
    while (loopgithub_next_line(&rest, &line)) left += core_buf_len(&line) + LOOPGITHUB_FRAME_BYTES;
    while (loopgithub_next_line(&log, &line)) {
        const bool fits = left <= most;
        left -= core_buf_len(&line) + LOOPGITHUB_FRAME_BYTES;
        if (!fits) continue;
        looptext_put(into, "> ");
        core_buf_put_str(into, core_buf_str(&line));
        core_buf_put_char(into, '\n');
    }
}
