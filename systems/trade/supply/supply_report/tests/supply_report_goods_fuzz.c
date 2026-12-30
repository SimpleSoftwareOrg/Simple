#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "systems/trade/supply/supply_report/tests/supply_report_goods_random.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (!goods_random_holds(data, size)) abort();
    return 0;
}
