#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/findingform/tests/findingformkit.h"

static findingformkit_text fuzz_sample;
static findingformkit_text fuzz_first;
static findingformkit_text fuzz_second;
static findingform fuzz_form;
static findingform fuzz_again;
static findingform fuzz_zeros;
static char fuzz_short[FINDINGFORMKIT_SHORT_ROOM];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static uint32_t count_lines(core_str_t text) {
    uint32_t lines = 1u;
    for (size_t place = 0u; place < text.len; place++) lines += text.ptr[place] == '\n' ? 1u : 0u;
    return lines;
}

static void check_short(const findingform *form) {
    core_buf_t into;
    require(core_buf_init(&into, fuzz_short, sizeof fuzz_short));
    if (form->whole && form->verdict == FINDINGFORM_REPAIR) {
        require(findingform_short(form, &into));
        require(core_buf_len(&into) <= FINDINGFORM_SHORT_BYTES);
    } else {
        require(!findingform_short(form, &into));
        require(core_buf_len(&into) == 0u);
    }
}

static void check_one(core_str_t text) {
    findingform_refusal refusal;
    memset(&fuzz_form, 1, sizeof fuzz_form);
    if (!findingform_read(text, &fuzz_form, &refusal)) {
        require(memcmp(&fuzz_form, &fuzz_zeros, sizeof fuzz_zeros) == 0);
        require(refusal.reason != FINDINGFORM_FINE && refusal.line <= count_lines(text));
        require(findingformkit_judge(&fuzz_form) == FINDINGFORM_DID_NOT_SAY);
        check_short(&fuzz_form);
        return;
    }
    core_str_t first = findingformkit_write(&fuzz_first, &fuzz_form);
    require(first.len == text.len && findingform_read(first, &fuzz_again, &refusal));
    require(core_str_eq(findingformkit_write(&fuzz_second, &fuzz_again), first));
    check_short(&fuzz_form);
}

static void check_changed(core_str_t input, core_str_t sample) {
    for (size_t place = 0u; place + 2u < input.len; place += 3u) {
        size_t spot = ((size_t)(uint8_t)input.ptr[place] * 256u + (uint8_t)input.ptr[place + 1u]) % sample.len;
        fuzz_sample.bytes[spot] = input.ptr[place + 2u];
    }
    check_one((core_str_t){fuzz_sample.bytes, sample.len});
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_str_t input = {size == 0u ? "" : (const char *)data, size};
    findingformkit_sample(&fuzz_form);
    core_str_t sample = findingformkit_write(&fuzz_sample, &fuzz_form);
    check_one(sample);
    check_one(input);
    check_changed(input, sample);
    return 0;
}
