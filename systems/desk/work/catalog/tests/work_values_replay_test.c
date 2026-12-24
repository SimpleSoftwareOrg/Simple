#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/work/catalog/work_catalog.h"

enum { REPLAY_HEADER = 2, REPLAY_PAYLOAD = 256, REPLAY_SHAPE = 1 };

typedef struct replay_last {
    uint8_t entry;
    uint8_t offset;
    uint8_t bytes;
    uint8_t needs_one;
    uint8_t last;
} replay_last;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static const uint8_t replay_seed_three[] = {0x29, 0x89, 0, 0, 0, 0, 0, 0, 0, 0x29, 0x0b, 0x29, 0x29};

static const replay_last replay_lasts[] = {
    {4, 7, 8, 6, WORK_STOP_MAX},        {9, 39, 48, 38, WORK_STOP_MAX},   {15, 39, 48, 38, WORK_STOP_MAX},
    {20, 74, 80, 72, WORK_STOP_MAX},    {27, 44, 48, 40, WORK_STOP_MAX},  {28, 37, 48, 36, WORK_STOP_MAX},
    {29, 44, 48, 0, WORK_STOP_MAX},     {30, 45, 48, 44, WORK_STOP_MAX},  {41, 8, 16, 0, WORK_STOP_MAX},
    {3, 7, 16, 6, WORK_PHASE_MAX},      {53, 44, 48, 0, WORK_STOP_REQ_MAX},
    {58, 12, 16, 0, WORK_CLUB_CLAIM_MAX},
};

static void t_the_recorded_input_of_seed_three(ctest_t *test) {
    CHECK_EQ_U64(test, LLVMFuzzerTestOneInput(replay_seed_three, sizeof replay_seed_three), 0);
}

static void t_every_record_with_its_last_value(ctest_t *test) {
    for (size_t index = 0u; index < sizeof replay_lasts / sizeof replay_lasts[0]; index++) {
        uint8_t input[REPLAY_HEADER + REPLAY_PAYLOAD] = {replay_lasts[index].entry, REPLAY_SHAPE};
        input[REPLAY_HEADER + replay_lasts[index].needs_one] = 1u;
        input[REPLAY_HEADER + replay_lasts[index].offset] = replay_lasts[index].last;
        CHECK_EQ_U64(test, LLVMFuzzerTestOneInput(input, REPLAY_HEADER + (size_t)replay_lasts[index].bytes), 0);
    }
}

CTEST_SUITE("work_values_replay", {"the_recorded_input_of_seed_three", t_the_recorded_input_of_seed_three},
            {"every_record_with_its_last_value", t_every_record_with_its_last_value})
