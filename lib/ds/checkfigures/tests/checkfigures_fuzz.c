#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "lib/ds/checkfigures/tests/checkfigures_model.h"

enum { CAPACITIES = 64 };

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size == 0) return 0;
    checkfigures_model_begin(data[0] % CAPACITIES);
    for (size_t at = 1; at + CHECKFIGURES_MODEL_RECORD <= size; at += CHECKFIGURES_MODEL_RECORD) {
        if (!checkfigures_model_step(data + at)) abort();
    }
    if (!checkfigures_model_same()) abort();
    return 0;
}
