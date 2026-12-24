#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/sim/machinesim/tests/machinekit.h"

enum { SEEDS = 100, FIGURES = 6 };

typedef struct figures {
    uint64_t values[FIGURES];
} figures;

static figures figures_of(const machinesim_profile *profile) {
    return (figures){{profile->cores_milli, profile->speed_permille, profile->memory_bytes, profile->disk_bytes,
                      profile->disk_ops, profile->network_bytes}};
}

static uint32_t zeros(const machinesim_profile *profile) {
    const figures all = figures_of(profile);
    uint32_t count = 0;
    for (uint32_t index = 0; index < FIGURES; index++) {
        count += all.values[index] == 0 ? 1u : 0u;
    }
    return count;
}

static bool is_near(const machinesim_profile *shape, const machinesim_profile *varied) {
    const figures left = figures_of(shape);
    const figures right = figures_of(varied);
    for (uint32_t index = 0; index < FIGURES; index++) {
        const uint64_t quarter = left.values[index] / 4u;
        if (right.values[index] < left.values[index] - quarter || right.values[index] > left.values[index] + quarter) {
            return false;
        }
    }
    return strcmp(shape->name, varied->name) == 0;
}

static uint32_t with_name(const char *name) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < MACHINESIM_PROFILES; index++) {
        count += strcmp(machinesim_profiles[index].name, name) == 0 ? 1u : 0u;
    }
    return count;
}

static void check_varied(ctest_t *test, const machinesim_profile *shape) {
    for (uint64_t seed = 0; seed < SEEDS; seed++) {
        simrng_t random;
        machinesim_profile varied;
        simrng_seed(&random, seed);
        varied = machinesim_vary(shape, &random);
        CHECK_EQ_U64(test, zeros(&varied), 0);
        CHECK(test, is_near(shape, &varied));
        CHECK(test, varied.memory_bytes != shape->memory_bytes);
    }
}

static void t_every_profile_is_usable(ctest_t *test) {
    for (uint32_t index = 0; index < MACHINESIM_PROFILES; index++) {
        const machinesim_profile *shape = &machinesim_profiles[index];
        CHECK(test, shape->name[0] != '\0');
        CHECK_EQ_U64(test, with_name(shape->name), 1);
        CHECK_EQ_U64(test, zeros(shape), 0);
        check_varied(test, shape);
    }
}

static void t_the_smallest_figures_never_vary_to_zero(ctest_t *test) {
    const machinesim_profile least = {"least", 1, 1, 1, 1, 1, 1};
    for (uint64_t seed = 0; seed < SEEDS; seed++) {
        simrng_t random;
        machinesim_profile varied;
        simrng_seed(&random, seed);
        varied = machinesim_vary(&least, &random);
        CHECK_EQ_U64(test, zeros(&varied), 0);
    }
}

static void t_the_same_seed_varies_the_same_way(ctest_t *test) {
    simrng_t random;
    figures seen[3];
    for (uint32_t index = 0; index < 3; index++) {
        machinesim_profile varied;
        simrng_seed(&random, index / 2u);
        varied = machinesim_vary(&machinesim_profiles[0], &random);
        seen[index] = figures_of(&varied);
    }
    CHECK_EQ_MEM(test, &seen[0], sizeof seen[0], &seen[1], sizeof seen[1]);
    CHECK(test, memcmp(&seen[0], &seen[2], sizeof seen[0]) != 0);
}

static void t_a_machine_keeps_the_profile_it_was_given(ctest_t *test) {
    static machinekit kit;
    CHECK(test, machinekit_open(&kit, 1));
    CHECK_EQ_STR(test, kit.machine.profile.name, machinesim_profiles[0].name);
    CHECK_EQ_U64(test, kit.machine.profile.memory_bytes, machinesim_profiles[0].memory_bytes);
}

CTEST_SUITE("machinesim_profile",
    {"every_profile_is_usable", t_every_profile_is_usable},
    {"the_smallest_figures_never_vary_to_zero", t_the_smallest_figures_never_vary_to_zero},
    {"the_same_seed_varies_the_same_way", t_the_same_seed_varies_the_same_way},
    {"a_machine_keeps_the_profile_it_was_given", t_a_machine_keeps_the_profile_it_was_given})
