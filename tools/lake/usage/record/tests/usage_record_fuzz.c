#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "tools/lake/usage/record/usage_record.h"

enum { FUZZ_LINE_BYTES = 2048 };

static usage_answer first_answer;
static usage_answer second_answer;
static usage_limit first_limit;
static usage_limit second_limit;
static char fuzz_built[FUZZ_LINE_BYTES];
static char fuzz_written[FUZZ_LINE_BYTES];

typedef struct fuzz_source {
    const uint8_t *data;
    size_t size;
    size_t position;
} fuzz_source;

static uint8_t next_byte(fuzz_source *source) {
    uint8_t value = 0;
    if (source->position < source->size) value = source->data[source->position];
    source->position++;
    return value;
}

static void expect(bool holds) {
    if (!holds) abort();
}

static void check_same(core_str_t line, const core_buf_t *written) {
    expect(!core_buf_overflow(written));
    expect(core_str_eq(line, core_buf_str(written)));
}

static void check_answer(core_str_t line) {
    core_buf_t written;
    expect(core_buf_init(&written, fuzz_written, sizeof fuzz_written));
    if (!usage_answer_read(&first_answer, line)) return;
    expect(line.len <= USAGE_ANSWER_LINE_BYTES);
    expect(usage_answer_write(&first_answer, &written));
    check_same(line, &written);
    expect(usage_answer_read(&second_answer, core_buf_str(&written)));
    expect(memcmp(&first_answer, &second_answer, sizeof first_answer) == 0);
}

static void check_limit(core_str_t line) {
    core_buf_t written;
    expect(core_buf_init(&written, fuzz_written, sizeof fuzz_written));
    if (!usage_limit_read(&first_limit, line)) return;
    expect(line.len <= USAGE_LIMIT_LINE_BYTES);
    expect(usage_limit_write(&first_limit, &written));
    check_same(line, &written);
    expect(usage_limit_read(&second_limit, core_buf_str(&written)));
    expect(memcmp(&first_limit, &second_limit, sizeof first_limit) == 0);
}

static void put_number(fuzz_source *source, core_buf_t *line) {
    uint8_t shape = next_byte(source);
    uint64_t value = 0;
    uint32_t index;
    if (shape % 8u == 0) return;
    if (shape % 8u == 1) core_buf_put_char(line, '0');
    for (index = 0; index < shape % 9u; index++) value = (value << 8) | next_byte(source);
    core_buf_put_u64(line, value);
    if (shape == UINT8_MAX) core_buf_put_char(line, '9');
}

static void put_text(fuzz_source *source, core_buf_t *line) {
    uint32_t length = next_byte(source) % 70u;
    uint8_t byte = next_byte(source);
    uint32_t index;
    if (byte % 4u == 0) length = length % 4u;
    for (index = 0; index < length; index++) core_buf_put_char(line, (char)(byte % 16u == 1 ? next_byte(source) : 'a'));
}

static void put_column(fuzz_source *source, core_buf_t *line, char shape) {
    static const char *const words[] = {"claude", "agy", "opencode", "record", "file", "0", "1", "x"};
    uint8_t byte = next_byte(source);
    if (byte == UINT8_MAX) shape = 't';
    if (shape == 't') put_text(source, line);
    if (shape == 'n') put_number(source, line);
    if (shape == 'h') core_buf_put_str(line, core_str_from_cstr(words[byte % 3u]));
    if (shape == 'f') core_buf_put_str(line, core_str_from_cstr(words[3u + byte % 2u]));
    if (shape == 'b') core_buf_put_str(line, core_str_from_cstr(words[5u + byte % 2u]));
}

static core_str_t build_line(fuzz_source *source, const char *shapes) {
    core_buf_t line;
    size_t count = strlen(shapes);
    size_t index;
    uint8_t change = next_byte(source);
    if (change == 1) count--;
    expect(core_buf_init(&line, fuzz_built, sizeof fuzz_built));
    for (index = 0; index < count; index++) {
        if (index > 0) core_buf_put_char(&line, '\t');
        put_column(source, &line, shapes[index]);
    }
    if (change == 2) core_buf_put_char(&line, '\t');
    return core_buf_str(&line);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    fuzz_source source = {data, size, 1};
    core_str_t raw = {NULL, 0};
    if (size == 0) return 0;
    if (data[0] % 3u == 0) {
        raw.len = size - 1 < sizeof fuzz_built ? size - 1 : sizeof fuzz_built;
        memcpy(fuzz_built, data + 1, raw.len);
        raw.ptr = fuzz_built;
        check_answer(raw);
        check_limit(raw);
    }
    if (data[0] % 3u == 1) check_answer(build_line(&source, "thnftttttnnnnnn"));
    if (data[0] % 3u == 2) check_limit(build_line(&source, "tttnnnbt"));
    return 0;
}
