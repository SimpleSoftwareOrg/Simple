#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/view/pageaddress/tests/kit.h"

enum { INPUT_BYTES = 400 };

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void address_require(bool holds) {
    if (!holds) abort();
}

static void read_then_write(core_str_t text) {
    pageaddress address;
    static char place[ADDRESS_KIT_TEXT_BYTES];
    core_buf_t written;
    const pageaddress_row *rows = address_kit_table();
    if (!pageaddress_read(rows, ADDRESS_KIT_FORMS, text, &address)) return;
    address_require(core_buf_init(&written, place, sizeof place));
    address_require(pageaddress_write(rows, ADDRESS_KIT_FORMS, &address, &written));
    address_require(core_str_eq(core_buf_str(&written), text));
}

static void read_a_sample_with_a_changed_tail(const uint8_t *data, size_t size) {
    static char text[INPUT_BYTES + ADDRESS_KIT_TEXT_BYTES];
    const char *sample = address_kit_forms[data[0] % ADDRESS_KIT_FORMS].sample;
    size_t length = strlen(sample);
    memcpy(text, sample, length);
    memcpy(text + length, data + 1, size - 1);
    read_then_write((core_str_t){text, length + size - 1});
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size == 0 || size > INPUT_BYTES) return 0;
    read_then_write((core_str_t){(const char *)data, size});
    read_a_sample_with_a_changed_tail(data, size);
    return 0;
}
