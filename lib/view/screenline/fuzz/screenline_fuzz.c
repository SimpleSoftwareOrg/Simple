#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "lib/view/screenline/screenline.h"

enum { INPUT_BYTES = 800 };

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void screenline_require(bool holds) {
    if (!holds) abort();
}

static void screenline_round(const screenline_limits *limits, core_str_t text) {
    static char place[INPUT_BYTES + 1];
    static screenline line;
    core_buf_t written;
    if (screenline_read(limits, text, &line) != 0) return;
    screenline_require(core_buf_init(&written, place, sizeof place));
    screenline_require(screenline_write(limits, &line, &written));
    screenline_require(core_str_eq(core_buf_str(&written), text));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static const screenline_limits club_lines = {96, 16, 1552, 0};
    static const screenline_limits long_lines = {640, 2, 1282, 0};
    if (size > INPUT_BYTES) return 0;
    core_str_t rest = {(const char *)data, size};
    core_str_t line = {NULL, 0};
    while (screenline_next(&rest, &line)) {
        screenline_round(&club_lines, line);
        screenline_round(&long_lines, line);
        screenline_require(screenline_title(line) == 0 || screenline_title(line) == 18);
    }
    return 0;
}
