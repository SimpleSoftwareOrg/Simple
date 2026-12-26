#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "tools/lake/usage/read/usage_read.h"

enum { FUZZ_LINE_BYTES = 2048, FUZZ_VALUES = 16, FUZZ_NAMES = 12, FUZZ_STREAMS = 2 };

typedef struct fuzz_stream {
    usage_line_kind (*read)(usage_reading *reading, core_str_t line);
    uint8_t harness;
    const char *names[FUZZ_NAMES];
    uint8_t usual[FUZZ_NAMES];
} fuzz_stream;

static const char *const fuzz_values[FUZZ_VALUES] = {
    "null", "0", "7", "9223372036854775807", "18446744073709551615", "-1", "1.5", "\"talk-1\"",
    "\"step_update\"", "\"step_finish\"", "\"DONE\"", "\"init\"", "\"\"", "[1]", "{}", "\"\\u00e4\""};

static const fuzz_stream fuzz_streams[FUZZ_STREAMS] = {
    {usage_agy_read,
     USAGE_AGY,
     {"{\"event\":", ",\"init\":{\"model\":", "},\"step_update\":{\"state\":", ",\"conversation_id\":", ",\"step_index\":",
      ",\"usage\":{\"input_tokens\":", ",\"cache_read_tokens\":", ",\"output_tokens\":", ",\"thinking_tokens\":",
      ",\"total_tokens\":", "}},\"other\":", ",\"more\":"},
     {8, 7, 10, 7, 2, 2, 2, 2, 1, 2, 13, 14}},
    {usage_opencode_read,
     USAGE_OPENCODE,
     {"{\"type\":", ",\"timestamp\":", ",\"sessionID\":", ",\"part\":{\"messageID\":", ",\"cost\":",
      ",\"tokens\":{\"input\":", ",\"output\":", ",\"reasoning\":", ",\"cache\":{\"read\":", ",\"write\":", "}}},\"other\":",
      ",\"more\":"},
     {9, 2, 7, 7, 6, 2, 2, 2, 2, 1, 13, 14}},
};

static usage_reading fuzz_reading;
static char fuzz_line[FUZZ_LINE_BYTES];
static char fuzz_written[USAGE_ANSWER_LINE_BYTES + 1];

static void expect(bool holds) {
    if (!holds) abort();
}

static usage_line_kind check_line(const fuzz_stream *stream, core_str_t line) {
    usage_line_kind kind = stream->read(&fuzz_reading, line);
    core_buf_t written;
    expect(kind != USAGE_LINE_LIMIT && fuzz_reading.limit.window[0] == '\0');
    if (kind != USAGE_LINE_ANSWER) {
        expect(fuzz_reading.answer.answer_id[0] == '\0' && fuzz_reading.answer.known == 0);
        return kind;
    }
    expect(core_buf_init(&written, fuzz_written, sizeof fuzz_written));
    expect(usage_answer_write(&fuzz_reading.answer, &written));
    expect(fuzz_reading.answer.harness == stream->harness);
    expect(strcmp(fuzz_reading.answer.model, fuzz_reading.file.model) == 0);
    return kind;
}

static core_str_t build_line(const fuzz_stream *stream, const uint8_t *data, size_t size) {
    core_buf_t line;
    size_t index;
    expect(core_buf_init(&line, fuzz_line, sizeof fuzz_line));
    for (index = 0; index < FUZZ_NAMES; index++) {
        uint8_t byte = index < size ? data[index] : 0;
        uint8_t value = byte % 4u == 1 ? byte / FUZZ_VALUES : stream->usual[index];
        core_buf_put_str(&line, core_str_from_cstr(stream->names[index]));
        core_buf_put_str(&line, core_str_from_cstr(fuzz_values[value]));
    }
    core_buf_put_char(&line, '}');
    expect(!core_buf_overflow(&line));
    return core_buf_str(&line);
}

static void check_stream(const fuzz_stream *stream, const uint8_t *data, size_t size) {
    core_str_t raw = {(const char *)data, size};
    core_str_t line;
    expect(usage_reading_open(&fuzz_reading, core_str_from_cstr("model-a"), data[0]));
    (void)check_line(stream, raw);
    line = build_line(stream, NULL, 0);
    expect(check_line(stream, line) == USAGE_LINE_ANSWER && !fuzz_reading.odd);
    line = build_line(stream, data + 2, size - 2);
    expect(check_line(stream, line) != USAGE_LINE_MALFORMED);
    line.len = (data[0] * 256u + data[1]) % line.len;
    expect(check_line(stream, line) == USAGE_LINE_MALFORMED);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    uint32_t index;
    if (size < 2) return 0;
    for (index = 0; index < FUZZ_STREAMS; index++) check_stream(&fuzz_streams[index], data, size);
    return 0;
}
