#include <stdint.h>
#include <stdlib.h>

#include "lib/view/screentext/screentext.h"

enum { TEXT_FUZZ_BYTES = 256 };

static unsigned char text_fuzz_place[TEXT_FUZZ_BYTES];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_str_t text = {.ptr = size == 0 ? "" : (const char *)data, .len = size};
    core_str_t folded = screentext_folded(text_fuzz_place, sizeof text_fuzz_place, text);
    if (folded.len > sizeof text_fuzz_place || folded.len > size || screentext_letters(text) > size) abort();
    bool address = screentext_has_address(folded);
    bool telephone = screentext_has_telephone(folded);
    if (size == 0 && (address || telephone || !screentext_blank(text))) abort();
    if (screentext_has_hidden(text) && screentext_letters(text) == 0) abort();
    if (screentext_has_gap(text) && screentext_letters(text) < 3) abort();
    return 0;
}
