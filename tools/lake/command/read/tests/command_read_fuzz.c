#include <stdlib.h>
#include <string.h>

#include "tools/lake/command/read/command_read.h"

enum { FUZZ_LINE_BYTES = 16384, FUZZ_TABS = 10 };

static const char *const fuzz_types[] = {"assistant", "user", "queue-operation", "attachment"};

static const char *const fuzz_items[] = {
    "{\"type\":\"tool_use\",\"id\":\"c1\",\"name\":\"Bash\",\"input\":{\"command\":\"make /a/marker\",\"run_in_background\":true}}",
    "{\"type\":\"tool_use\",\"id\":\"c2\",\"name\":\"TaskStop\",\"input\":{\"task_id\":\"b7\"}}",
    "{\"type\":\"tool_result\",\"tool_use_id\":\"c1\",\"content\":\"marker\"}",
    "{\"type\":\"tool_result\",\"tool_use_id\":\"c1\",\"is_error\":true,\"content\":\"Exit code 2\\nmarker\"}",
    "{\"type\":\"tool_result\",\"tool_use_id\":\"c1\",\"content\":[{\"type\":\"text\",\"text\":\"Command running in background with ID: b7. marker\"}]}",
    "{\"type\":\"tool_result\",\"tool_use_id\":\"c1\",\"content\":\"marker\\nCommand running in background with ID: b7. x\\nSession cwd remains /marker\"}",
    "{\"type\":\"text\",\"text\":\"<task-notification><tool-use-id>c1</tool-use-id><status>killed</status><summary>marker</summary>\"}",
    "{\"content\":[[{\"type\":\"image\"}],{}],\"type\":\"tool_result\",\"tool_use_id\":\"c3\"}",
    "{\"type\":\"tool_use\",\"id\":7,\"name\":\"Bash\",\"input\":[{\"command\":\"marker\"}]}",
    "[{\"type\":\"tool_use\",\"id\":\"c4\",\"name\":\"Bash\"}]",
    "\"marker\"",
};

enum { FUZZ_TYPES = sizeof fuzz_types / sizeof fuzz_types[0], FUZZ_ITEMS = sizeof fuzz_items / sizeof fuzz_items[0] };

static const command_words fuzz_pass = {NULL, 0};
static command_reading fuzz_reading;
static char fuzz_line[FUZZ_LINE_BYTES];
static char fuzz_rows[COMMAND_ROWS_BYTES];

static void expect(bool holds) {
    if (!holds) abort();
}

static uint32_t read_line(core_str_t line) {
    core_buf_t rows;
    size_t index;
    size_t tabs = 0;
    size_t ends = 0;
    uint32_t count;
    expect(core_buf_init(&rows, fuzz_rows, sizeof fuzz_rows));
    count = command_read(&fuzz_reading, line, &rows);
    if (count == 0) expect(core_buf_len(&rows) == 0);
    for (index = 0; index < core_buf_len(&rows); index++) {
        expect((fuzz_rows[index] >= ' ' && fuzz_rows[index] <= '~') || fuzz_rows[index] == '\t' || fuzz_rows[index] == '\n');
        tabs += fuzz_rows[index] == '\t' ? 1 : 0;
        ends += fuzz_rows[index] == '\n' ? 1 : 0;
    }
    expect(ends == count && tabs == (size_t)count * FUZZ_TABS);
    return count;
}

static core_str_t build_line(const uint8_t *data, size_t size) {
    core_buf_t line;
    size_t index;
    expect(core_buf_init(&line, fuzz_line, sizeof fuzz_line));
    core_buf_put_str(&line, core_str_from_cstr("{\"message\":{\"content\":["));
    for (index = 1; index < size && index < 64; index++) {
        if (index > 1) core_buf_put_char(&line, ',');
        core_buf_put_str(&line, core_str_from_cstr(fuzz_items[data[index] % FUZZ_ITEMS]));
    }
    core_buf_put_str(&line, core_str_from_cstr("]},\"timestamp\":\"2023-11-14T22:13:20.123Z\",\"type\":\""));
    core_buf_put_str(&line, core_str_from_cstr(fuzz_types[data[0] % FUZZ_TYPES]));
    core_buf_put_str(&line, core_str_from_cstr("\"}"));
    expect(!core_buf_overflow(&line));
    return core_buf_str(&line);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    const core_str_t raw = {(const char *)data, size};
    core_str_t line;
    uint64_t malformed;
    if (size < 3) return 0;
    command_reading_start(&fuzz_reading, &fuzz_pass);
    (void)read_line(raw);
    line = build_line(data + 2, size - 2);
    malformed = fuzz_reading.counts.malformed;
    (void)read_line(line);
    expect(fuzz_reading.counts.malformed == malformed && strstr(fuzz_rows, "marker") == NULL);
    line.len = (data[0] * 256u + data[1]) % line.len;
    expect(read_line(line) == 0 && fuzz_reading.counts.malformed == malformed + 1);
    return 0;
}
