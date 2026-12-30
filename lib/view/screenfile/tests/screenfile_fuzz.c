#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/view/screenfile/tests/screenfile_kit.h"

enum { FUZZ_BYTES = SCREENFILE_TEXT_BYTES + 1, FUZZ_WAYS = 3 };

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void fuzz_require(bool holds) {
    if (!holds) abort();
}

static void fuzz_check(const char *said) {
    fuzz_require(strstr(said, "given back") == NULL);
    fuzz_require(strcmp(said, "words without a fault") != 0 && strcmp(said, "a fault without words") != 0);
}

static size_t fuzz_changed(char *text, const char *whole, const uint8_t *data, size_t size) {
    size_t length = strlen(whole);
    memcpy(text, whole, length);
    for (size_t index = 0; index + 2 < size; index += 3) text[(data[index] | (size_t)data[index + 1] << 8) % length] = (char)data[index + 2];
    return length;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static char text[FUZZ_BYTES];
    if (size == 0 || size > sizeof text) return 0;
    const uint8_t way = data[0] % FUZZ_WAYS;
    size_t length = size - 1;
    if (way == 0) memcpy(text, data + 1, length);
    if (way == 1) length = fuzz_changed(text, file_kit_block, data + 1, size - 1);
    if (way == 2) length = fuzz_changed(text, file_kit_page, data + 1, size - 1);
    const core_str_t whole = {.ptr = text, .len = length};
    fuzz_check(file_kit_check("loans", whole));
    fuzz_check(file_kit_page_check("shelf", whole));
    return 0;
}
