#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/landorder/tests/landorder_kit.h"

enum { FUZZ_CHANGES = 16, FUZZ_CHANGE_BYTES = 3, FUZZ_BYTES = 1024 };

static landorder_kit_text fuzz_text;
static landorder fuzz_order;
static const landorder fuzz_zeros;
static char fuzz_bytes[FUZZ_BYTES];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void fuzz_require(bool holds) {
    if (!holds) {
        abort();
    }
}

static uint32_t fuzz_lines(core_str_t input) {
    uint32_t count = 1;
    for (size_t place = 0; place < input.len; place++) {
        count += input.ptr[place] == '\n' ? 1u : 0u;
    }
    return count;
}

static bool fuzz_taken(core_str_t input, landorder_form form, size_t cut) {
    landorder_refusal refusal;
    memset(&fuzz_order, 1, sizeof fuzz_order);
    refusal = landorder_read(&fuzz_order, form, input);
    if (refusal.fault != LANDORDER_FINE) {
        fuzz_require(memcmp(&fuzz_order, &fuzz_zeros, sizeof fuzz_order) == 0);
        fuzz_require(refusal.line <= fuzz_lines(input));
        return false;
    }
    fuzz_require(refusal.line == 0u && fuzz_order.form == form);
    fuzz_require(core_str_eq(landorder_kit_write(&fuzz_text, &fuzz_order), input));
    refusal = landorder_read(&fuzz_order, form, (core_str_t){input.ptr, input.len - 1u - cut % input.len});
    fuzz_require(refusal.fault == LANDORDER_CUT_OFF);
    return true;
}

static size_t fuzz_two(const uint8_t *data) {
    return (size_t)data[0] << 8 | data[1];
}

static void fuzz_changed(const uint8_t *data, size_t size) {
    landorder_form form = (landorder_form)(size == 0u ? 1u : data[0] % LANDORDER_KIT_FORMS + 1u);
    core_str_t sample = core_str_from_cstr(landorder_kit_texts[form - LANDORDER_FORM_FIT]);
    size_t cut = size > 2u ? fuzz_two(data + 1) : 0u;
    fuzz_require(sample.len < sizeof fuzz_bytes);
    memcpy(fuzz_bytes, sample.ptr, sample.len);
    fuzz_require(fuzz_taken((core_str_t){fuzz_bytes, sample.len}, form, cut));
    for (size_t change = 0; change < FUZZ_CHANGES && FUZZ_CHANGE_BYTES * (change + 1u) < size; change++) {
        const uint8_t *next = data + 1u + FUZZ_CHANGE_BYTES * change;
        memcpy(fuzz_bytes + fuzz_two(next) % sample.len, next + 2, 1);
        (void)fuzz_taken((core_str_t){fuzz_bytes, sample.len}, form, cut);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_str_t input = {size == 0u ? "" : (const char *)data, size};
    for (landorder_form form = LANDORDER_FORM_FIT; form <= LANDORDER_FORM_NOT_AGREED; form++) {
        (void)fuzz_taken(input, form, size);
    }
    fuzz_changed(data, size);
    return 0;
}
