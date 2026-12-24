#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/guestmon/catalog/guestmon_catalog.h"
#include "systems/desk/guest/catalog/guest_catalog.h"

enum { REPLAY_HEADER = 2, REPLAY_PAYLOAD = 64, REPLAY_SHAPE = 1 };

typedef struct replay_last {
    uint8_t entry;
    uint8_t offset;
    uint8_t last;
} replay_last;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static const replay_last replay_lasts[] = {
    {5, 12, GUEST_KEY_MAX}, {30, 12, GUEST_KEY_MAX}, {44, 8, GUESTMON_KEY_CODE_MAX},
};

static void t_every_record_with_its_last_key(ctest_t *test) {
    for (size_t index = 0u; index < sizeof replay_lasts / sizeof replay_lasts[0]; index++) {
        uint8_t input[REPLAY_HEADER + REPLAY_PAYLOAD] = {replay_lasts[index].entry, REPLAY_SHAPE};
        input[REPLAY_HEADER + replay_lasts[index].offset] = replay_lasts[index].last;
        CHECK_EQ_U64(test, LLVMFuzzerTestOneInput(input, sizeof input), 0);
    }
}

CTEST_SUITE("guest_values_replay", {"every_record_with_its_last_key", t_every_record_with_its_last_key})
