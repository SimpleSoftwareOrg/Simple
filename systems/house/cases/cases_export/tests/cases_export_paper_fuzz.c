#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/house/cases/cases_export/src/cases_export_paper_parts.h"
#include "systems/house/cases/cases_export/tests/cases_export_paper_kit.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { INPUT_MOST = 4096, OUT_BYTES = 65536, LINE_MOST = 4096 };

static cases_export_paper paper;
static unsigned char room[OUT_BYTES];
static char input[INPUT_MOST];

static void require(bool holds) {
    if (!holds) abort();
}

static void check_line(const char *line, size_t bytes) {
    require(bytes >= 1u && bytes <= LINE_MOST && line[0] == '|');
    for (size_t place = 0; place < bytes; place++) {
        unsigned char byte = line[place] & UINT8_MAX;
        require((byte >= ' ' && byte != 0x7F) || byte == '\t');
    }
}

static void check_block(core_str_t text) {
    size_t start = 0;
    for (size_t place = 0; place < text.len; place++) {
        if (text.ptr[place] != '\n') continue;
        check_line(text.ptr + start, place - start);
        start = place + 1u;
    }
    require(start == text.len);
}

static void check_short(core_str_t text) {
    const char *end = memchr(text.ptr, '\n', text.len);
    size_t first = 0;
    require(end != NULL);
    first = (size_t)(end - text.ptr);
    for (size_t place = 0; place < first; place++) require((unsigned char)text.ptr[place] >= ' ' || text.ptr[place] == '\t');
    for (size_t place = first; place + 1u < text.len; place++) {
        if (text.ptr[place] == '\n') require(text.len - place > 4u && memcmp(text.ptr + place, "\n|+ ", 4) == 0);
    }
    check_block((core_str_t){text.ptr + first + 1u, text.len - first - 1u});
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t length = size < INPUT_MOST ? size : INPUT_MOST;
    memcpy(input, data, length);
    cases_export_paper_begin(&paper, room, sizeof room);
    cases_export_paper_block(&paper, (core_str_t){input, length});
    require(!paper.broken && !core_buf_overflow(&paper.out));
    check_block(core_buf_str(&paper.out));
    cases_export_paper_begin(&paper, room, sizeof room);
    cases_export_paper_short(&paper, (core_str_t){input, length});
    core_buf_put_char(&paper.out, '\n');
    check_short(core_buf_str(&paper.out));
    return 0;
}
