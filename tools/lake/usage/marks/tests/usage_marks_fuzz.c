#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "tools/lake/usage/marks/usage_marks.h"

enum { FUZZ_CAPACITY = 16, FUZZ_TEXT_BYTES = 65536, FUZZ_LINE_BYTES = 6, FUZZ_LINES = 20, FUZZ_COLUMN = 4 };

static const usage_list_kind fuzz_kind_rows[] = {{"rows", 1}, {"stream", 2}};
static const usage_list_kinds fuzz_kinds = {fuzz_kind_rows, 2};

static usage_source fuzz_sources[FUZZ_CAPACITY];
static usage_mark fuzz_numbers[FUZZ_CAPACITY];
static slotindex fuzz_index;
static usage_marks fuzz_marks = {{fuzz_sources, &fuzz_index, FUZZ_CAPACITY, 0, 0}, fuzz_numbers, 0};
static char fuzz_text[FUZZ_TEXT_BYTES];
static char fuzz_written[FUZZ_TEXT_BYTES];

static void expect(bool holds) {
    if (!holds) abort();
}

static bool read_nothing(void *context, core_str_t path, usage_piece *piece) {
    (void)context;
    (void)path;
    (void)piece;
    return false;
}

static void check_file(uint32_t index) {
    static const usage_files closed = {read_nothing, NULL};
    usage_source now = fuzz_sources[index];
    usage_mark mark;
    expect(fuzz_numbers[index].offset <= now.size);
    expect(usage_marks_rule(&fuzz_marks, &now, &closed, &mark) == USAGE_MARK_SKIP);
    expect(mark.offset == fuzz_numbers[index].offset && mark.check == fuzz_numbers[index].check);
    now.changed_us ^= 1;
    expect(usage_marks_rule(&fuzz_marks, &now, &closed, &mark) == USAGE_MARK_WHOLE && mark.offset == 0);
}

static bool check_marks(core_str_t text) {
    bool accepted = usage_marks_read(&fuzz_marks, text, &fuzz_kinds);
    core_buf_t written;
    uint32_t index;
    expect(core_buf_init(&written, fuzz_written, sizeof fuzz_written));
    if (!accepted) {
        expect(fuzz_marks.files.count == 0);
        return false;
    }
    for (index = 0; index < fuzz_marks.files.count; index++) {
        check_file(index);
        usage_mark_write(&fuzz_numbers[index], &fuzz_sources[index], &fuzz_kinds, &written);
    }
    usage_marks_end(fuzz_marks.answers_bytes, &written);
    expect(core_buf_overflow(&written) || core_str_eq(core_buf_str(&written), text));
    return true;
}

static void put_number(core_buf_t *text, uint64_t number) {
    core_buf_put_u64(text, number);
    core_buf_put_char(text, '\t');
}

static void put_line(core_buf_t *text, const uint8_t *bytes, size_t row) {
    put_number(text, bytes[1]);
    put_number(text, bytes[2] * UINT64_C(72340172838076673));
    core_buf_put_str(text, core_str_from_cstr(bytes[0] == 1 ? "stream\t\t" : "stream\t-\t"));
    core_buf_put_str(text, core_str_from_cstr("-\t"));
    put_number(text, bytes[3]);
    put_number(text, bytes[0] == 2 ? bytes[FUZZ_COLUMN] : 255u);
    put_number(text, row);
    core_buf_put_char(text, '/');
    core_buf_put_u64(text, row);
    if (bytes[0] == 3) core_buf_put_char(text, (char)bytes[FUZZ_COLUMN + 1]);
    core_buf_put_char(text, '\n');
}

static core_str_t build_marks(const uint8_t *data, size_t size) {
    core_buf_t text;
    size_t row;
    expect(core_buf_init(&text, fuzz_text, sizeof fuzz_text));
    for (row = 0; (row + 1) * FUZZ_LINE_BYTES <= size && row < FUZZ_LINES; row++) {
        put_line(&text, data + row * FUZZ_LINE_BYTES, row);
    }
    usage_marks_end(size, &text);
    return core_buf_str(&text);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_str_t raw = {(const char *)data, size};
    core_str_t built;
    (void)check_marks(raw);
    built = build_marks(data, size);
    (void)check_marks(built);
    built.len--;
    expect(!check_marks(built));
    return 0;
}
