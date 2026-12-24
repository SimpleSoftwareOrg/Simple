#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "tools/lake/usage/lines/usage_lines.h"

enum { FUZZ_WINDOW = 16 };

typedef struct fuzz_file {
    const uint8_t *data;
    size_t size;
    size_t step;
} fuzz_file;

static char fuzz_window[FUZZ_WINDOW];

static void expect(bool holds) {
    if (!holds) abort();
}

static bool read_some(void *context, core_str_t path, usage_piece *piece) {
    const fuzz_file *file = context;
    (void)path;
    expect(piece->capacity > 0 && piece->offset + piece->capacity <= file->size);
    piece->length = piece->capacity < file->step ? piece->capacity : file->step;
    memcpy(piece->bytes, file->data + piece->offset, piece->length);
    return true;
}

static void check_lines(usage_lines *lines, const fuzz_file *file, size_t capacity) {
    size_t start = 0;
    size_t place;
    uint64_t too_long = 0;
    core_str_t line;
    for (place = 0; place < file->size; place++) {
        if (file->data[place] != '\n') continue;
        if (place - start < capacity) {
            expect(usage_lines_next(lines, &line) && line.len == place - start);
            expect(line.len == 0 || memcmp(line.ptr, file->data + start, line.len) == 0);
            expect(lines->whole == place + 1);
        } else {
            too_long++;
        }
        start = place + 1;
    }
    expect(!usage_lines_next(lines, &line) && !lines->failed);
    expect(lines->whole == start && lines->too_long == too_long);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    fuzz_file file = {data, size, 0};
    usage_lines lines;
    size_t capacity;
    if (size < 2) return 0;
    file = (fuzz_file){data + 2, size - 2, 1u + data[0] % FUZZ_WINDOW};
    capacity = 1u + data[1] % FUZZ_WINDOW;
    memset(&lines, 0, sizeof lines);
    lines.files = (usage_files){read_some, &file};
    lines.size = file.size;
    expect(usage_lines_start(&lines, fuzz_window, capacity));
    check_lines(&lines, &file, capacity);
    return 0;
}
