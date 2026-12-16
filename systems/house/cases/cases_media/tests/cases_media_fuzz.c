#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/house/cases/cases_media/tests/cases_media_kit.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { STEP_BYTES = 6, STEPS_MAX = 48, SEEDS = 5, MODEL_PARTS = 4 };

static cases_media_state state;

static void require(bool holds) {
    if (!holds) abort();
}

static uint32_t model_fate(uint8_t seed, uint32_t part) {
    uint8_t hash[CASES_HASH_BYTES];
    uint32_t fate = CASES_MEDIA_UNKNOWN;
    media_kit_hash(hash, seed, part);
    for (uint32_t index = 0; index < state.book.count; index++) {
        const cases_media_item *item = &state.book.items[index];
        const cases_media_part *parts = cases_media_parts(&state.book, item);
        require(parts != NULL);
        for (uint32_t slot = 0; slot < item->parts; slot++) {
            if (memcmp(parts[slot].hash, hash, sizeof hash) != 0) continue;
            if (item->erased == 0u) return CASES_MEDIA_USED;
            fate = CASES_MEDIA_ERASED;
        }
    }
    return fate;
}

static void step(const uint8_t *bytes) {
    media_kit_item item = {.media = bytes[1], .owner = bytes[2] % 4u, .owner_kind = bytes[3] % 4u, .parts = bytes[4] % 70u,
                           .seed = bytes[5] % SEEDS};
    if (bytes[0] % 8u == 4u) {
        media_kit_remove(&state, bytes[1], bytes[2] % 4u);
        return;
    }
    if (bytes[0] % 4u == 0u) {
        media_kit_erase(&state, bytes[1] % 3u, bytes[2] % 4u);
        return;
    }
    media_kit_store(&state, &item);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    memset(&state, 0, sizeof state);
    for (size_t place = 0; place + STEP_BYTES <= size && place < (size_t)STEPS_MAX * STEP_BYTES; place += STEP_BYTES) {
        step(data + place);
    }
    for (uint8_t seed = 0; seed < SEEDS; seed++) {
        for (uint32_t part = 0; part < MODEL_PARTS; part++) require(media_kit_fate(&state, seed, part) == model_fate(seed, part));
    }
    return 0;
}
