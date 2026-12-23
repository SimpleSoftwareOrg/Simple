#include <stdlib.h>

#include "systems/desk/shared/key_plan/key_plan.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void fuzz_require(bool holds) {
    if (!holds) abort();
}

static void fuzz_balanced(const key_plan_step *steps, uint32_t count) {
    uint32_t held = 0;
    for (uint32_t index = 0; index < count; index++) {
        fuzz_require(steps[index].key_code >= GUEST_KEY_A && steps[index].key_code <= GUEST_KEY_MAX);
        held += steps[index].pressed != 0 ? 1u : 0u;
        held -= steps[index].pressed != 0 ? 0u : 1u;
    }
    fuzz_require(held == 0 && count % 2u == 0);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    key_plan_step steps[KEY_PLAN_STEPS_MAX];
    uint64_t total = 0;
    uint64_t summed = 0;
    bool counted = key_plan_text_count(data, size, &total);
    for (size_t offset = 0; offset < size;) {
        uint32_t code_point = 0;
        size_t used = key_plan_decode(data + offset, size - offset, &code_point);
        uint32_t count = used == 0 ? 0 : key_plan_code_point(code_point, steps);
        fuzz_require(count <= KEY_PLAN_STEPS_MAX);
        fuzz_balanced(steps, count);
        if (count == 0) {
            fuzz_require(!counted);
            return 0;
        }
        summed += count;
        offset += used;
    }
    fuzz_require(counted && summed == total);
    return 0;
}
