#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "lib/ds/textpool/tests/textpool_model.h"

enum { HEAD = 3 };

static model g_model;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static void begin_with_gaps(void) {
    for (uint32_t which = 0; which < MODEL_TEXTS; which++) require(model_step(&g_model, MODEL_PUT, which));
    for (uint32_t which = 0; which < MODEL_TEXTS; which += 2) require(model_step(&g_model, MODEL_DROP, which));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < HEAD) return 0;
    model_begin(&g_model, data[0] % (MODEL_BYTES + 1u), data[1] % (MODEL_ROWS + 1u));
    if (data[2] % 2 == 0) begin_with_gaps();
    for (size_t at = HEAD; at < size; at++) {
        require(model_step(&g_model, (model_action)(data[at] % MODEL_ACTIONS), data[at] / MODEL_ACTIONS));
    }
    return 0;
}
