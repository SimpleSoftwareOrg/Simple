#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "tools/lake/usage/read/usage_read.h"

enum { FUZZ_LINE_BYTES = 8192, FUZZ_VALUE_BYTES = 16 };

static const char *const fuzz_names[] = {
    "\"message\":{\"id\":",
    ",\"model\":",
    ",\"usage\":{\"input_tokens\":",
    ",\"cache_read_input_tokens\":",
    ",\"cache_creation_input_tokens\":",
    ",\"cache_creation\":{\"ephemeral_5m_input_tokens\":",
    ",\"ephemeral_1h_input_tokens\":",
    "},\"output_tokens\":",
    ",\"output_tokens_details\":{\"thinking_tokens\":",
    "},\"speed\":",
    ",\"service_tier\":",
    "}},\"quotaLimits\":{\"rateLimitType\":",
    ",\"resetsAt\":",
    "},\"sessionId\":",
    ",\"agentId\":",
    ",\"timestamp\":",
    ",\"type\":",
};
static const char *const fuzz_values[] = {
    "null",
    "0",
    "7",
    "18446744073709551615",
    "-1",
    "\"msg_1\"",
    "\"<synthetic>\"",
    "\"standard\"",
    "\"fast\"",
    "\"seven_day\"",
    "\"2023-11-14T22:13:20.000Z\"",
    "\"assistant\"",
    "{}",
    "[1]",
    "\"\"",
    "9223372036854775",
};
static const uint8_t fuzz_usual[] = {5, 5, 2, 2, 2, 2, 2, 2, 1, 7, 7, 9, 15, 5, 5, 10, 11};

enum { FUZZ_NAMES = sizeof fuzz_names / sizeof fuzz_names[0] };

_Static_assert(sizeof fuzz_values / sizeof fuzz_values[0] == FUZZ_VALUE_BYTES, "a value for each half byte");
_Static_assert(sizeof fuzz_usual == FUZZ_NAMES, "a usual value for each name");

static usage_reading fuzz_reading;
static char fuzz_line[FUZZ_LINE_BYTES];
static char fuzz_written[USAGE_ANSWER_LINE_BYTES + 1];

static void expect(bool holds) {
    if (!holds) abort();
}

static usage_line_kind check_line(core_str_t line) {
    usage_line_kind kind = usage_claude_read(&fuzz_reading, line);
    core_buf_t written;
    expect(core_buf_init(&written, fuzz_written, sizeof fuzz_written));
    if (kind == USAGE_LINE_ANSWER) expect(usage_answer_write(&fuzz_reading.answer, &written));
    if (kind == USAGE_LINE_LIMIT) expect(usage_limit_write(&fuzz_reading.limit, &written));
    if (kind != USAGE_LINE_ANSWER) expect(fuzz_reading.answer.answer_id[0] == '\0' && fuzz_reading.answer.known == 0);
    if (kind != USAGE_LINE_LIMIT) expect(fuzz_reading.limit.window[0] == '\0' && !fuzz_reading.limit.refused);
    if (kind == USAGE_LINE_LIMIT) expect(!fuzz_reading.limit.used_known && fuzz_reading.limit.refused);
    return kind;
}

static core_str_t build_line(const uint8_t *data, size_t size) {
    core_buf_t line;
    size_t index;
    expect(core_buf_init(&line, fuzz_line, sizeof fuzz_line));
    core_buf_put_char(&line, '{');
    for (index = 0; index < FUZZ_NAMES; index++) {
        uint8_t byte = index < size ? data[index] : 0;
        uint8_t value = byte % 4u == 1 ? byte / FUZZ_VALUE_BYTES : fuzz_usual[index];
        core_buf_put_str(&line, core_str_from_cstr(fuzz_names[index]));
        core_buf_put_str(&line, core_str_from_cstr(fuzz_values[value]));
    }
    core_buf_put_char(&line, '}');
    expect(!core_buf_overflow(&line));
    return core_buf_str(&line);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_str_t raw = {(const char *)data, size};
    core_str_t line;
    if (size < 2) return 0;
    (void)check_line(raw);
    line = build_line(data + 2, size - 2);
    expect(check_line(line) != USAGE_LINE_MALFORMED);
    line.len = (data[0] * 256u + data[1]) % line.len;
    expect(check_line(line) == USAGE_LINE_MALFORMED);
    return 0;
}
