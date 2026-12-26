#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/outbook/tests/outbook_plain.h"
#include "lib/sim/simrng/simrng.h"

enum { STEPS = 20000, SHAPES = 3, CHOICES = 17, WORKSPACES = 4, LONGEST_WAIT_S = 4000, BACK_S = 5000, BYTES = 200 };

typedef struct shape {
    uint64_t seed;
    uint32_t rows;
    uint64_t memory;
    uint64_t disk;
} shape;

static const shape shapes[SHAPES] = {{1135, 18, 900, 700}, {1136, 8, 5000, 5000}, {1137, 1, 100, 100}};
static const outbook_action choices[CHOICES] = {
    OUTBOOK_PLAIN_PUT,  OUTBOOK_PLAIN_PUT,   OUTBOOK_PLAIN_PUT,   OUTBOOK_PLAIN_PUT,  OUTBOOK_PLAIN_PUT,  OUTBOOK_PLAIN_USE,
    OUTBOOK_PLAIN_USE,  OUTBOOK_PLAIN_PIN,   OUTBOOK_PLAIN_UNPIN, OUTBOOK_PLAIN_UNPIN, OUTBOOK_PLAIN_DONE, OUTBOOK_PLAIN_LOSE,
    OUTBOOK_PLAIN_NEXT, OUTBOOK_PLAIN_CARRY, OUTBOOK_PLAIN_CARRY, OUTBOOK_PLAIN_CARRY, OUTBOOK_PLAIN_CARRY};
static outbook_plain g_plain;
static simrng_t g_random;
static uint64_t g_now_s;

static outbook_step next_step(void) {
    outbook_step step = {.action = choices[simrng_below(&g_random, CHOICES)]};
    uint64_t number = simrng_below(&g_random, OUTBOOK_PLAIN_OUTPUTS);
    while (step.number < number) step.number++;
    g_now_s += simrng_below(&g_random, LONGEST_WAIT_S);
    step.size = (number * 37 + (simrng_below(&g_random, 16) == 0 ? 1 : 0)) % BYTES;
    step.workspace = simrng_below(&g_random, WORKSPACES);
    step.now_s = simrng_below(&g_random, 8) == 0 ? g_now_s - BACK_S : g_now_s;
    step.place = number % 2 == 0 ? OUTBOOK_MEMORY : OUTBOOK_DISK;
    return step;
}

static uint32_t good_steps(const shape *form) {
    uint32_t good = 0;
    simrng_seed(&g_random, form->seed);
    outbook_plain_begin(&g_plain, form->rows, form->memory, form->disk);
    g_now_s = BACK_S;
    while (good < STEPS) {
        outbook_step step = next_step();
        if (!outbook_plain_step(&g_plain, &step)) break;
        good++;
    }
    return good;
}

static void t_random_steps_agree_with_the_plain_model(ctest_t *test) {
    for (uint32_t index = 0; index < SHAPES; index++) {
        CHECK_EQ_U64(test, good_steps(&shapes[index]), STEPS);
        CHECK(test, g_plain.fulls >= 20);
        CHECK(test, g_plain.drops >= 400);
        CHECK(test, g_plain.moves >= 100 || index != 0);
    }
}

CTEST_SUITE("outbook_model", {"random_steps_agree_with_the_plain_model", t_random_steps_agree_with_the_plain_model})
