#include <string.h>

#include "tools/lake/command/kind/command_kind.h"

void command_kinds_start(command_kinds *kinds, const command_words *pass, command_write_fn write, void *context) {
    kinds->pass = pass;
    kinds->write = write;
    kinds->context = context;
    kinds->length = 0;
}

static void keep(command_kinds *kinds, core_str_t bytes) {
    size_t room = sizeof kinds->line - kinds->length;
    size_t kept = bytes.len < room ? bytes.len : room;
    if (kept == 0) return;
    memcpy(kinds->line + kinds->length, bytes.ptr, kept);
    kinds->length += kept;
}

static bool write_kind(command_kinds *kinds) {
    char text[COMMAND_KIND_BYTES + 2];
    core_str_t command = {kinds->line, kinds->length};
    core_buf_t kind;
    kinds->length = 0;
    if (!core_buf_init(&kind, text, sizeof text)) return false;
    if (!command_kind(&kinds->scan, kinds->pass, command, &kind)) return false;
    core_buf_put_char(&kind, '\n');
    return !core_buf_overflow(&kind) && kinds->write(kinds->context, text, core_buf_len(&kind));
}

bool command_kinds_feed(command_kinds *kinds, core_str_t bytes) {
    const core_str_t line_end = {"\n", 1};
    core_str_t line;
    while (core_str_split_once(bytes, line_end, &line, &bytes)) {
        keep(kinds, line);
        if (!write_kind(kinds)) return false;
    }
    keep(kinds, line);
    return true;
}

bool command_kinds_end(command_kinds *kinds) {
    return kinds->length == 0 || write_kind(kinds);
}
