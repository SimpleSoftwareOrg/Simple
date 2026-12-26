#include <stdlib.h>
#include <string.h>

#include "lib/view/drawnsigns/tests/drawnsigns_kit.h"

static void drawnsigns_fuzz_require(bool good) {
    if (!good) abort();
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_str_t text = {.ptr = (const char *)data, .len = size};
    drawnsigns_walk walk;
    drawnsigns_sign sign;
    size_t place = 0;
    uint32_t expected_number = 0;
    drawnsigns_walk_begin(&walk, text, drawnsigns_kit_letters(), drawnsigns_kit_bundle());
    while (drawnsigns_walk_next(&walk, &sign)) {
        drawnsigns_fuzz_require(sign.start == place);
        drawnsigns_fuzz_require(sign.bytes > 0);
        drawnsigns_fuzz_require(sign.bytes <= size - place);
        drawnsigns_fuzz_require(sign.kind <= DRAWNSIGNS_NOT_SHOWN);
        if (sign.kind == DRAWNSIGNS_BROWSER) {
            drawnsigns_fuzz_require(drawnsigns_kit_table_knows((core_str_t){.ptr = text.ptr + sign.start, .len = sign.bytes}));
        }
        if (sign.line_break) {
            drawnsigns_fuzz_require(sign.number == 0);
        } else {
            expected_number++;
            drawnsigns_fuzz_require(sign.number == expected_number);
        }
        place += sign.bytes;
    }
    drawnsigns_fuzz_require(place == size);
    drawnsigns_walk_begin(&walk, text, NULL, drawnsigns_kit_bundle());
    while (drawnsigns_walk_next(&walk, &sign)) {
        if (!sign.line_break) drawnsigns_fuzz_require(sign.kind == DRAWNSIGNS_NOT_SHOWN);
    }
    return 0;
}
