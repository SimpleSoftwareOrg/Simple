#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/readers/readers.h"
#include "lib/ds/readers/tests/readers_kit.h"
#include "lib/sim/simrng/simrng.h"

enum { SEED = 1176, ROUNDS = 2000, FACTS = 9, GROWTH = 4, GUARDS = 5 };

typedef struct tally {
    uint32_t fewer;
    uint32_t splits;
    uint32_t classes[READERS_CLASS_3 + 1];
} tally;

static readers_answer g_before;
static readers_answer g_after;

static void raise_word(readers_word *word) {
    *word = *word == READERS_NO ? READERS_UNKNOWN : READERS_YES;
}

static void raise_guards(readers_guards *guards) {
    static const readers_guards after[GUARDS] = {
        [READERS_GUARDS_UNTOUCHED] = READERS_GUARDS_EQUAL,
        [READERS_GUARDS_EQUAL] = READERS_GUARDS_TIGHTER,
        [READERS_GUARDS_TIGHTER] = READERS_GUARDS_UNKNOWN,
        [READERS_GUARDS_UNKNOWN] = READERS_GUARDS_LOOSER,
        [READERS_GUARDS_LOOSER] = READERS_GUARDS_LOOSER,
    };
    *guards = after[*guards];
}

static void add_a_fact(simrng_t *random, readers_change *facts) {
    uint64_t which = simrng_below(random, FACTS);
    if (which < READERS_KIT_WORDS) raise_word(readers_kit_word(facts, (uint32_t)which));
    if (which == READERS_KIT_WORDS) raise_guards(&facts->guards);
    if (which == READERS_KIT_WORDS + 1) facts->modules += (uint32_t)simrng_below(random, GROWTH);
    if (which == READERS_KIT_WORDS + 2) facts->code_modules += (uint32_t)simrng_below(random, GROWTH);
}

static uint32_t others(const readers_answer *answer) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < answer->count; index++) found += answer->tasks[index].other_model ? 1u : 0u;
    return found;
}

static uint32_t owners(const readers_answer *answer) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < answer->count; index++) found += answer->tasks[index].role == READERS_OWNER ? 1u : 0u;
    return found;
}

static void compare(tally *counted) {
    counted->fewer += g_after.class < g_before.class ? 1u : 0u;
    counted->fewer += g_after.wanted < g_before.wanted ? 1u : 0u;
    counted->classes[g_after.class]++;
    if (g_after.rc != READERS_LISTED) return;
    counted->fewer += others(&g_after) < others(&g_before) ? 1u : 0u;
    counted->fewer += owners(&g_after) < owners(&g_before) ? 1u : 0u;
}

static void one_round(simrng_t *random, tally *counted) {
    readers_change facts = readers_kit_change(1);
    (void)readers_of_change(&facts, &g_before);
    while (g_before.rc == READERS_LISTED) {
        add_a_fact(random, &facts);
        (void)readers_of_change(&facts, &g_after);
        compare(counted);
        g_before = g_after;
    }
    counted->splits += g_before.rc == READERS_SPLIT ? 1u : 0u;
}

static void t_more_facts_never_mean_fewer_readers(ctest_t *test) {
    simrng_t random;
    tally counted = {0};
    simrng_seed(&random, SEED);
    for (uint32_t round = 0; round < ROUNDS; round++) one_round(&random, &counted);
    CHECK_EQ_U64(test, counted.fewer, 0);
    CHECK_EQ_U64(test, counted.splits, ROUNDS);
    CHECK(test, counted.classes[READERS_CLASS_1] > 0);
    CHECK(test, counted.classes[READERS_CLASS_2] > 0);
    CHECK(test, counted.classes[READERS_CLASS_3] > 0);
}

CTEST_SUITE("readers_more", {"more_facts_never_mean_fewer_readers", t_more_facts_never_mean_fewer_readers})
