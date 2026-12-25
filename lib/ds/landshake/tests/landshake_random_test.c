#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/landshake/landshake.h"
#include "lib/sim/simrng/simrng.h"

enum { CHECKS = 100000, SEED = 1191, BORDER = 1000, FIGURES = 101, FAST_MS = 0, SLOW_MS = 10001 };

typedef struct old_check {
    uint32_t run_ms;
    uint32_t reds;
    uint32_t runs;
    uint32_t taken_for_new;
    uint32_t most_runs;
} old_check;

typedef struct tally {
    uint32_t taken_for_new;
    uint32_t most_runs;
} tally;

static landshake_question unnoticed(uint32_t run_ms) {
    return (landshake_question){.change = {1, 1}, .run_ms = run_ms, .touched = true};
}

static uint32_t open_pairs(ctest_t *test, uint32_t run_ms, uint32_t most_open) {
    landshake_question question = unnoticed(run_ms);
    uint32_t open = 0;
    for (uint32_t pair = 0; pair < FIGURES * FIGURES; pair++) {
        question.ahead = (landshake_counts){pair / FIGURES, pair % FIGURES};
        if (landshake_next(&question).kind != LANDSHAKE_RUN_AHEAD) continue;
        CHECK(test, question.ahead.reds + question.ahead.greens <= most_open);
        CHECK(test, question.ahead.reds == 0 || question.ahead.greens == 0);
        open++;
    }
    return open;
}

static void t_no_question_needs_more_than_60_runs(ctest_t *test) {
    CHECK_EQ_U64(test, open_pairs(test, FAST_MS, 59), 62);
    CHECK_EQ_U64(test, open_pairs(test, SLOW_MS, 19), 22);
}

static landshake_answer follow(const old_check *check, simrng_t *random) {
    landshake_question question = unnoticed(check->run_ms);
    landshake_answer answer = landshake_next(&question);
    while (answer.kind == LANDSHAKE_RUN_AHEAD) {
        if (simrng_below(random, check->runs) < check->reds) question.ahead.reds++;
        else question.ahead.greens++;
        answer = landshake_next(&question);
    }
    return answer;
}

static tally ask_often(const old_check *check) {
    simrng_t random;
    tally seen = {0};
    simrng_seed(&random, SEED);
    for (uint32_t index = 0; index < CHECKS; index++) {
        landshake_answer answer = follow(check, &random);
        uint32_t runs = answer.ahead.reds + answer.ahead.greens;
        if (answer.kind == LANDSHAKE_NEW_HERE) seen.taken_for_new++;
        if (runs > seen.most_runs) seen.most_runs = runs;
    }
    return seen;
}

static uint32_t distance(uint32_t left, uint32_t right) {
    return left > right ? left - right : right - left;
}

static void t_a_rare_flake_stays_a_guess(ctest_t *test) {
    static const old_check checks[] = {{FAST_MS, 3, 19, 3, 60},     {FAST_MS, 1, 10, 180, 60},    {FAST_MS, 1, 20, 4607, 60},
                                       {FAST_MS, 1, 50, 29755, 60}, {SLOW_MS, 3, 19, 3216, 20},   {SLOW_MS, 1, 10, 12158, 20},
                                       {SLOW_MS, 1, 20, 35849, 20}, {SLOW_MS, 1, 50, 66761, 20}};
    for (uint32_t index = 0; index < sizeof checks / sizeof checks[0]; index++) {
        tally seen = ask_often(&checks[index]);
        CHECK(test, distance(seen.taken_for_new, checks[index].taken_for_new) <= BORDER);
        CHECK(test, seen.most_runs <= checks[index].most_runs);
    }
}

CTEST_SUITE("landshake_random",
            {"no_question_needs_more_than_60_runs", t_no_question_needs_more_than_60_runs},
            {"a_rare_flake_stays_a_guess", t_a_rare_flake_stays_a_guess})
