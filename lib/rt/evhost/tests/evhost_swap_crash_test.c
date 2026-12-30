#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evhost/tests/swap_kit.h"
#include "lib/rt/evhost/tests/version_kit.h"

enum { STEPS_LEAST = 20, LAST_VALUE = 50 };

static bool push_some(uint64_t from) {
    if (evhost_kit_ask(from, ACT_ORDER) != EVHOST_OK || evhost_kit_job(from + 1u) != EVHOST_OK) return false;
    return evhost_kit_ask(from + 2u, ACT_REPLY) == EVHOST_OK && evhost_run(&kit_host, NULL) == EVHOST_OK;
}

static void swap_there_and_back(void) {
    evhost_config config;
    swap_kit_make(0);
    swap_kit_make(1);
    config = swap_kit_config(0);
    if (evhost_kit_open(&config, NULL) != EVHOST_OK || !push_some(1) || swap_kit_to(1) != EVHOST_OK) return;
    if (!push_some(11) || swap_kit_to(0) != EVHOST_OK || !push_some(21)) return;
    if (kit_drain(NULL) == EVHOST_IDLE) evhost_close(&kit_host);
}

static void expect_whole(ctest_t *test, uint32_t number) {
    evhost_config config;
    uint32_t count;
    swap_kit_make(0);
    swap_kit_make(1);
    config = swap_kit_config(number);
    CHECK_EQ_I64(test, evhost_kit_open(&config, NULL), EVHOST_OK);
    CHECK_EQ_I64(test, evhost_kit_ask(LAST_VALUE, ACT_ORDER), EVHOST_OK);
    CHECK_EQ_I64(test, kit_drain(NULL), EVHOST_IDLE);
    CHECK(test, kit_states_match());
    count = kit_walk();
    CHECK(test, version_kit_explained(0, count));
    CHECK_EQ_U64(test, kit_count_kind(count, FRONT, DESK_ORDER), kit_count_kind(count, BACK, BACK_ORDER));
    CHECK_EQ_U64(test, kit_count_kind(count, BACK, WORK_DONE), kit_count_kind(count, FRONT, FRONT_DONE));
    evhost_close(&kit_host);
}

static void t_a_swap_writes_the_version_before_the_new_code_writes(ctest_t *test) {
    uint32_t count;
    evhost_kit_reset();
    swap_there_and_back();
    CHECK(test, !evhost_is_open(&kit_host));
    count = kit_walk();
    CHECK(test, version_kit_explained(0, count));
    CHECK_EQ_U64(test, kit_count_kind(count, FRONT, EV_KIND_VERSION), 3);
    CHECK_EQ_U64(test, kit_count_kind(count, BACK, EV_KIND_VERSION), 1);
    CHECK_EQ_U64(test, kit_count_kind(count, FRONT, EV_KIND_STARTED), 1);
}

static void t_a_death_at_every_file_step_leaves_a_whole_file(ctest_t *test) {
    uint64_t steps;
    evhost_kit_reset();
    swap_there_and_back();
    steps = simfs_steps(&kit_fs);
    CHECK(test, steps > STEPS_LEAST);
    for (uint64_t step = 1; step <= steps; step++) {
        for (uint32_t number = 0; number < SWAP_BOXES; number++) {
            evhost_kit_reset();
            CHECK(test, simfs_fault(&kit_fs, &(simfs_fault_t){SIMFS_FAULT_DIE, step}));
            swap_there_and_back();
            CHECK(test, simfs_revive(&kit_fs));
            kit_process_died();
            expect_whole(test, number);
        }
    }
}

CTEST_SUITE("evhost_swap_crash",
            {"a_swap_writes_the_version_before_the_new_code_writes", t_a_swap_writes_the_version_before_the_new_code_writes},
            {"a_death_at_every_file_step_leaves_a_whole_file", t_a_death_at_every_file_step_leaves_a_whole_file})
