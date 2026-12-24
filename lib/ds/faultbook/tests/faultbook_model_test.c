#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/faultbook/faultbook.h"
#include "lib/ds/faultbook/tests/faultbook_model.h"
#include "lib/sim/simrng/simrng.h"

enum { BOOKS = 30, FACTS = 1000, SEED = 1830, ENOUGH = 20, WHATS = FAULTBOOK_SWEEP_NOT_TAKEN + 1, HOWS = FAULTBOOK_CONTROL_TAKEN_OUT + 1 };

static faultbook g_book;
static faultbook_model g_model;
static uint32_t g_taken[WHATS];
static uint32_t g_ended[HOWS];
static uint32_t g_failed;

static uint32_t agreed_facts(uint64_t seed) {
    simrng_t random;
    simrng_seed(&random, seed);
    memset(&g_book, 0, sizeof g_book);
    memset(&g_model, 0, sizeof g_model);
    for (uint32_t count = 0; count < FACTS; count++) {
        faultbook_fact fact = faultbook_model_draw(&g_model, simrng_u64(&random));
        uint32_t step = g_model.step;
        if (!faultbook_model_step(&g_model, &g_book, &fact)) return count;
        if (g_model.step != step) g_taken[fact.what]++;
    }
    return FACTS;
}

static void t_drawn_facts_give_the_book_of_a_slow_model(ctest_t *test) {
    memset(g_taken, 0, sizeof g_taken);
    memset(g_ended, 0, sizeof g_ended);
    g_failed = 0;
    for (uint32_t book = 0; book < BOOKS; book++) {
        CHECK_EQ_U64(test, agreed_facts(SEED + book), FACTS);
        CHECK(test, faultbook_model_replays(&g_model, &g_book));
        for (uint32_t index = 0; index < g_book.count; index++) {
            g_ended[g_book.faults[index].how]++;
            if (g_book.faults[index].control == FAULTBOOK_CONTROL_NOT_ENOUGH) g_failed++;
        }
    }
    for (uint32_t what = FAULTBOOK_OPENED; what < WHATS; what++) CHECK(test, g_taken[what] > ENOUGH);
    for (uint32_t how = FAULTBOOK_STANDS_OPEN; how < FAULTBOOK_CONTROL_TAKEN_OUT; how++) CHECK(test, g_ended[how] > ENOUGH);
    CHECK(test, g_failed > ENOUGH);
}

CTEST_SUITE("faultbook_model",
            {"drawn_facts_give_the_book_of_a_slow_model", t_drawn_facts_give_the_book_of_a_slow_model})
