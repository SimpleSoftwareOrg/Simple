#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "systems/trade/recipes/trade_drain/tests/trade_drain_model.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (!trade_drain_model_check(data, size)) abort();
    return 0;
}
