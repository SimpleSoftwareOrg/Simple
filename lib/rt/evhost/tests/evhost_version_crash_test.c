#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evhost/tests/version_kit.h"

enum { STEPS_LEAST = 20 };

static evhost_config first;
static evhost_config second;

static void choose(uint16_t group_steps) {
    first = version_kit_config(VERSION_FIRST);
    second = version_kit_config(VERSION_SECOND);
    first.group_steps = group_steps;
    second.group_steps = group_steps;
}

static void both_programs(void) {
    if (version_kit_run(&first, 3)) (void)version_kit_run(&second, 4);
}

static uint64_t steps_of_both(uint16_t group_steps) {
    evhost_kit_reset();
    choose(group_steps);
    both_programs();
    return simfs_steps(&kit_fs);
}

static void expect_explained(ctest_t *test) {
    uint32_t before = kit_walk();
    uint32_t count;
    if (before == UINT32_MAX) before = 0;
    CHECK(test, version_kit_explained(0, before));
    CHECK(test, version_kit_run(&second, 5));
    count = kit_walk();
    CHECK(test, version_kit_explained(0, count));
    CHECK(test, version_kit_written_by(before, count, VERSION_SECOND));
}

static void die_everywhere(ctest_t *test, uint16_t group_steps) {
    uint64_t steps = steps_of_both(group_steps);
    CHECK(test, steps > STEPS_LEAST);
    for (uint64_t step = 1; step <= steps; step++) {
        evhost_kit_reset();
        choose(group_steps);
        CHECK(test, simfs_fault(&kit_fs, &(simfs_fault_t){SIMFS_FAULT_DIE, step}));
        both_programs();
        CHECK(test, simfs_revive(&kit_fs));
        kit_process_died();
        expect_explained(test);
    }
}

static void t_the_number_is_explained_before_it_is_used(ctest_t *test) {
    uint32_t count;
    evhost_kit_reset();
    choose(KIT_GROUP_STEPS);
    both_programs();
    count = kit_walk();
    CHECK(test, version_kit_explained(0, count));
    CHECK_EQ_U64(test, kit_count_kind(count, FRONT, EV_KIND_VERSION), 2);
    CHECK_EQ_U64(test, kit_records[1].kind, EV_KIND_VERSION);
    CHECK_EQ_U64(test, kit_records[2].kind, EV_KIND_STARTED);
    CHECK_EQ_U64(test, kit_records[2].number, 1);
    CHECK_EQ_U64(test, kit_records[2].group, kit_records[1].group);
}

static void t_the_number_is_explained_after_a_death_at_every_file_step(ctest_t *test) {
    die_everywhere(test, KIT_GROUP_STEPS);
}

static void t_the_number_is_explained_when_every_step_is_a_group(ctest_t *test) {
    die_everywhere(test, 1);
}

CTEST_SUITE("evhost_version_crash",
            {"the_number_is_explained_before_it_is_used", t_the_number_is_explained_before_it_is_used},
            {"the_number_is_explained_after_a_death_at_every_file_step",
             t_the_number_is_explained_after_a_death_at_every_file_step},
            {"the_number_is_explained_when_every_step_is_a_group",
             t_the_number_is_explained_when_every_step_is_a_group})
