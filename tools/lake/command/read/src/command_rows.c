#include <string.h>

#include "tools/lake/command/read/command_read.h"

void command_rows_start(command_rows *rows, const command_words *pass, command_write_fn write, void *context) {
    command_reading_start(&rows->reading, pass);
    rows->write = write;
    rows->context = context;
    rows->length = 0;
}

static void keep(command_rows *rows, core_str_t bytes) {
    const size_t room = sizeof rows->line - rows->length;
    const size_t kept = bytes.len < room ? bytes.len : room;
    if (kept == 0) return;
    memcpy(rows->line + rows->length, bytes.ptr, kept);
    rows->length += kept;
}

static bool write_rows(command_rows *rows) {
    const core_str_t line = {rows->line, rows->length};
    core_buf_t text;
    rows->length = 0;
    if (!core_buf_init(&text, rows->text, sizeof rows->text)) return false;
    return command_read(&rows->reading, line, &text) == 0 || rows->write(rows->context, rows->text, core_buf_len(&text));
}

bool command_rows_feed(command_rows *rows, core_str_t bytes) {
    while (bytes.len > 0) {
        const char *end = memchr(bytes.ptr, '\n', bytes.len);
        const core_str_t line = {bytes.ptr, end == NULL ? bytes.len : (size_t)(end - bytes.ptr)};
        keep(rows, line);
        if (end == NULL) return true;
        if (!write_rows(rows)) return false;
        bytes.ptr += line.len + 1;
        bytes.len -= line.len + 1;
    }
    return true;
}

bool command_rows_end(command_rows *rows) {
    return rows->length == 0 || write_rows(rows);
}
