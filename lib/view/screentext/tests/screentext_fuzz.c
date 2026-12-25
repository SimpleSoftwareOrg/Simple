#include <stdint.h>
#include <stdlib.h>

#include "lib/view/screentext/screentext.h"

enum { TEXT_FUZZ_BYTES = 256 };

static unsigned char text_fuzz_place[TEXT_FUZZ_BYTES];

static void text_fuzz_marks(core_str_t text) {
    size_t letters = screentext_letters(text);
    if (letters > text.len || (text.len == 0 && !screentext_blank(text))) abort();
    if (screentext_has_hidden(text) && letters == 0) abort();
    if (screentext_has_gap(text) && letters < 3) abort();
}

static void text_fuzz_folded(core_str_t text) {
    core_str_t folded = screentext_folded(text_fuzz_place, sizeof text_fuzz_place, text);
    if (folded.len > sizeof text_fuzz_place || folded.len > text.len) abort();
    bool address = screentext_has_address(folded);
    bool telephone = screentext_has_telephone(folded);
    if (text.len == 0 && (address || telephone)) abort();
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_str_t text = {.ptr = size == 0 ? "" : (const char *)data, .len = size};
    text_fuzz_marks(text);
    text_fuzz_folded(text);
    return 0;
}
