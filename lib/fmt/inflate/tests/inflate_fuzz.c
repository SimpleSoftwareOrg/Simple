#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/inflate/inflate.h"
#include "lib/fmt/inflate/tests/inflate_fixtures.h"

enum { FUZZ_OUTPUT_BYTES = 256 };

typedef struct inflate_fuzz_target {
    uint8_t bytes[FUZZ_OUTPUT_BYTES];
    size_t length;
} inflate_fuzz_target;

typedef struct inflate_fuzz_seed {
    const uint8_t *bytes;
    size_t length;
} inflate_fuzz_seed;

static inflate_state fuzz_state;
static inflate_fuzz_target fuzz_target;
static bool fuzz_seeded;

static const inflate_fuzz_seed FUZZ_SEEDS[] = {
    {INFLATE_FIXTURE_STORED, sizeof INFLATE_FIXTURE_STORED},
    {INFLATE_FIXTURE_FIXED, sizeof INFLATE_FIXTURE_FIXED},
    {INFLATE_FIXTURE_DYNAMIC, sizeof INFLATE_FIXTURE_DYNAMIC},
    {INFLATE_FIXTURE_MIXED, sizeof INFLATE_FIXTURE_MIXED},
    {INFLATE_FIXTURE_LENGTH_258, sizeof INFLATE_FIXTURE_LENGTH_258},
    {INFLATE_FIXTURE_DISTANCE_32768, sizeof INFLATE_FIXTURE_DISTANCE_32768},
    {INFLATE_FIXTURE_EMPTY, sizeof INFLATE_FIXTURE_EMPTY},
    {INFLATE_FIXTURE_BAD_CODE_MISSING, sizeof INFLATE_FIXTURE_BAD_CODE_MISSING},
    {INFLATE_FIXTURE_BAD_BLOCK_STORED, sizeof INFLATE_FIXTURE_BAD_BLOCK_STORED},
    {INFLATE_FIXTURE_BAD_DISTANCE, sizeof INFLATE_FIXTURE_BAD_DISTANCE}
};

static bool inflate_fuzz_sink(void *context, const uint8_t *bytes, size_t length) {
    inflate_fuzz_target *target = context;
    if (target->length > sizeof target->bytes || length > sizeof target->bytes - target->length) {
        abort();
    }
    memcpy(target->bytes + target->length, bytes, length);
    target->length += length;
    return true;
}

static void inflate_fuzz_run(const uint8_t *data, size_t size) {
    fuzz_target.length = 0;
    inflate_request request = {data, size, FUZZ_OUTPUT_BYTES, inflate_fuzz_sink, &fuzz_target};
    (void)inflate_stream(&fuzz_state, &request);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (!fuzz_seeded) {
        for (size_t index = 0; index < sizeof FUZZ_SEEDS / sizeof FUZZ_SEEDS[0]; index++) {
            inflate_fuzz_run(FUZZ_SEEDS[index].bytes, FUZZ_SEEDS[index].length);
        }
        fuzz_seeded = true;
    }
    inflate_fuzz_run(data, size);
    return 0;
}
