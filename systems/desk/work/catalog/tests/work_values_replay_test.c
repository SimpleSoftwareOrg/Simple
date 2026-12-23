#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/work/catalog/work_catalog.h"

enum { REPLAY_HEADER = 2, REPLAY_PAYLOAD = 256, REPLAY_SHAPE = 1 };

typedef struct replay_stop {
    uint8_t entry;
    uint8_t offset;
    uint8_t bytes;
} replay_stop;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static const uint8_t replay_seed_three[] = {0x29, 0x89, 0, 0, 0, 0, 0, 0, 0, 0x29, 0x0b, 0x29, 0x29};

static const replay_stop replay_stops[] = {
    {4, 7, 8}, {9, 39, 48}, {15, 39, 48}, {20, 74, 80}, {27, 44, 48}, {28, 37, 48}, {29, 44, 48}, {30, 45, 48}, {41, 8, 16},
};

static void t_the_recorded_input_of_seed_three(ctest_t *test) {
    CHECK_EQ_U64(test, LLVMFuzzerTestOneInput(replay_seed_three, sizeof replay_seed_three), 0);
}

static void t_every_stop_record_with_the_last_reason(ctest_t *test) {
    for (size_t index = 0u; index < sizeof replay_stops / sizeof replay_stops[0]; index++) {
        uint8_t input[REPLAY_HEADER + REPLAY_PAYLOAD] = {replay_stops[index].entry, REPLAY_SHAPE};
        input[REPLAY_HEADER + replay_stops[index].offset] = WORK_STOP_MAX;
        CHECK_EQ_U64(test, LLVMFuzzerTestOneInput(input, REPLAY_HEADER + (size_t)replay_stops[index].bytes), 0);
    }
}

CTEST_SUITE("work_values_replay", {"the_recorded_input_of_seed_three", t_the_recorded_input_of_seed_three},
            {"every_stop_record_with_the_last_reason", t_every_stop_record_with_the_last_reason})
