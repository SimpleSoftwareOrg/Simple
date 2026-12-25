#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/moverule/tests/moverule_kit.h"
#include "lib/sim/simrng/simrng.h"

enum { ROUNDS = 100000, SEED = 1219, MOST = 6, ENOUGH = 10000, NEAR = 10000 };

typedef enum { NOBODY = 0, HOLDER, OTHER, SORTS } sort;

static simrng_t g_random;
static moverule_machine g_machines[MOST];
static moverule_question g_question;

static uint32_t below(uint32_t most) {
    return simrng_below(&g_random, most) & UINT32_MAX;
}

static uint64_t random_missing(void) {
    uint64_t few = below(2000);
    uint64_t values[] = {0, 0, MOVERULE_UNKNOWN, few, MOVERULE_UNKNOWN - 1};
    return values[below(5)];
}

static uint64_t random_link(void) {
    static const uint64_t values[] = {0, 1, UINT64_MAX, 1000000, 1000000000, UINT64_MAX - 1};
    return values[below(6)];
}

static uint64_t random_wait(bool near) {
    static const uint64_t values[] = {0, 1000000, UINT64_MAX - 1, UINT64_MAX};
    return near ? below(NEAR) : values[below(4)];
}

static uint32_t random_speed(void) {
    static const uint32_t values[] = {0, 1, 500, 1000, 2000, UINT32_MAX};
    return values[below(6)];
}

static moverule_job random_job(bool near) {
    static const uint64_t inputs[] = {0, 1000, 1000000000, UINT64_MAX - 1, UINT64_MAX};
    static const uint32_t works[] = {0, 1, 60000, UINT32_MAX};
    moverule_job job;
    job.input_bytes = inputs[below(5)];
    job.work_ms = near ? below(NEAR) : works[below(4)];
    return job;
}

static moverule_machine random_machine(bool near) {
    moverule_machine machine;
    machine.missing_bytes = random_missing();
    machine.link_bytes_per_s = random_link();
    machine.wait_ms = random_wait(near);
    machine.speed_milli = random_speed();
    machine.open = below(4) != 0;
    machine.fits = below(4) != 0;
    return machine;
}

static void random_question(void) {
    bool near = below(2) == 0;
    g_question.machines = g_machines;
    g_question.job = random_job(near);
    g_question.count = below(MOST + 1);
    for (uint32_t index = 0; index < g_question.count; index++) g_machines[index] = random_machine(near);
}

static bool takes(const moverule_machine *machine) {
    return machine->open && machine->fits;
}

static bool nobody_takes(void) {
    for (uint32_t index = 0; index < g_question.count; index++) {
        if (takes(&g_machines[index])) return false;
    }
    return true;
}

static sort sort_of(ctest_t *test, uint32_t machine) {
    if (machine == MOVERULE_NO_MACHINE) {
        CHECK(test, nobody_takes());
        return NOBODY;
    }
    CHECK(test, machine < g_question.count);
    if (machine >= g_question.count) return NOBODY;
    CHECK(test, takes(&g_machines[machine]));
    return g_question.job.input_bytes == 0 || g_machines[machine].missing_bytes == 0 ? HOLDER : OTHER;
}

static void t_the_answer_is_an_open_machine_with_room_or_none(ctest_t *test) {
    uint32_t seen[SORTS] = {0};
    simrng_seed(&g_random, SEED);
    for (uint32_t round = 0; round < ROUNDS; round++) {
        moverule_answer answer;
        moverule_answer plain;
        random_question();
        answer = moverule_place(&g_question);
        plain = moverule_kit_plain(&g_question);
        CHECK_EQ_U64(test, answer.machine, plain.machine);
        CHECK_EQ_U64(test, answer.end_ms, plain.end_ms);
        seen[sort_of(test, answer.machine)]++;
    }
    for (uint32_t index = 0; index < SORTS; index++) CHECK(test, seen[index] > ENOUGH);
}

CTEST_SUITE("moverule_random", {"the_answer_is_an_open_machine_with_room_or_none", t_the_answer_is_an_open_machine_with_room_or_none})
