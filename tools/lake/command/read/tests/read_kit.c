#include "tools/lake/command/read/tests/read_kit.h"

enum { KIT_LINE_BYTES = 262144, KIT_NOTICE_BYTES = 1024 };

static const char kit_end[] = "},\"timestamp\":\"2023-11-14T22:13:20.123Z\",\"sessionId\":\"s-1\",\"agentId\":\"a1\"}";

static command_reading reading;
static char line_bytes[KIT_LINE_BYTES];
static char written[COMMAND_ROWS_BYTES];
static char shortened[COMMAND_ROWS_BYTES];
static char notice_bytes[KIT_NOTICE_BYTES];

const char *rows_of_bytes(const char *line, size_t length) {
    static const core_str_t names[] = {{"lane.sh", 7}};
    static const command_words pass = {names, 1};
    const core_str_t text = {line, length};
    core_buf_t rows;
    command_reading_start(&reading, &pass);
    if (!core_buf_init(&rows, written, sizeof written)) return "no buffer";
    return command_read(&reading, text, &rows) == reading.counts.rows ? written : "wrong count";
}

const char *rows_of(const char *line) {
    const core_str_t text = core_str_from_cstr(line);
    return rows_of_bytes(text.ptr, text.len);
}

static const char *with_marks(const char *rows) {
    core_str_t rest = core_str_from_cstr(rows);
    core_str_t part;
    core_buf_t text;
    if (!core_buf_init(&text, shortened, sizeof shortened)) return "no buffer";
    while (core_str_split_once(rest, core_str_from_cstr("\t1700000000123\ts-1\ta1\t"), &part, &rest)) {
        core_buf_put_str(&text, part);
        core_buf_put_char(&text, '@');
    }
    core_buf_put_str(&text, part);
    return shortened;
}

const char *rows_in(const char *before, const char *content) {
    core_buf_t line;
    if (!core_buf_init(&line, line_bytes, sizeof line_bytes)) return "no buffer";
    core_buf_put_str(&line, core_str_from_cstr(before));
    core_buf_put_str(&line, core_str_from_cstr(content));
    core_buf_put_str(&line, core_str_from_cstr(kit_end));
    return core_buf_overflow(&line) ? "too long for the kit" : with_marks(rows_of_bytes(line_bytes, core_buf_len(&line)));
}

const char *rows_of_calls(const char *content) {
    return rows_in("{\"type\":\"assistant\",\"message\":{\"role\":\"assistant\",\"content\":", content);
}

const char *rows_of_results(const char *content) {
    return rows_in("{\"cwd\":\"/a\",\"type\":\"user\",\"message\":{\"role\":\"user\",\"content\":", content);
}

const command_counts *counts_of_last(void) {
    return &reading.counts;
}

const char *notice_of(const char *before, const char *rest) {
    core_buf_t text;
    if (!core_buf_init(&text, notice_bytes, sizeof notice_bytes)) return "no buffer";
    core_buf_put_str(&text, core_str_from_cstr(before));
    core_buf_put_str(&text, core_str_from_cstr("<task-notification>\\n<task-id>b7</task-id>\\n<tool-use-id>c</tool-use-id>\\n"));
    core_buf_put_str(&text, core_str_from_cstr("<output-file>/a</output-file>\\n"));
    core_buf_put_str(&text, core_str_from_cstr(rest));
    return core_buf_overflow(&text) ? "too long for the kit" : notice_bytes;
}
