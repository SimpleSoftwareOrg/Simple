#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/freshrule/freshrule.h"
#include "lib/ds/freshrule/tests/freshrule_kit.h"
#include "lib/sim/simrng/simrng.h"

enum { SEED = 1277, MONTHS = 100, DAYS = 30, TARGETS = 40, MOST_PROOFS = 510, FRESH_IS_RED = 1, STORED_IS_RED = 2 };

typedef struct month {
    freshrule_past past;
    freshrule_night night;
    freshrule_target fresh[TARGETS];
    freshrule_target stored[TARGETS];
    freshrule_proof proofs[MOST_PROOFS];
    uint32_t proof_count;
    uint64_t number;
    uint64_t bad_from;
    uint64_t target;
    uint64_t kind;
} month;

typedef struct tally {
    uint32_t planted;
    uint32_t found;
    uint32_t same;
    uint32_t not_done;
} tally;

static month g_month;
static tally g_tally;
static simrng_t g_random;
static freshrule_result g_result;

static void answer(uint8_t engine) {
    g_month.number++;
    g_month.proofs[g_month.proof_count] = freshrule_kit_proof(g_month.number, engine, 7);
    g_month.proof_count++;
}

static void some_answers(void) {
    uint64_t count = 1 + simrng_below(&g_random, 8);
    for (uint64_t index = 0; index < count; index++) answer(simrng_below(&g_random, 2) == 0 ? 5 : 6);
}

static void plant(void) {
    if (g_month.kind != 0 || simrng_below(&g_random, 6) != 0) return;
    g_month.target = 1 + simrng_below(&g_random, TARGETS);
    g_month.kind = 1 + simrng_below(&g_random, 2);
    g_month.bad_from = g_month.number + 1;
    g_tally.planted++;
}

static freshrule_build build_of(freshrule_target *rows, bool holds_the_red) {
    for (uint32_t index = 0; index < TARGETS; index++) {
        bool red = holds_the_red && index + 1u == g_month.target;
        rows[index] = (freshrule_target){index + 1u, red ? FRESHRULE_RED : FRESHRULE_GREEN};
    }
    return (freshrule_build){{rows, TARGETS}, freshrule_kit_digest(1), freshrule_kit_digest(5), freshrule_kit_digest(7)};
}

static bool ask(void) {
    bool answered = simrng_below(&g_random, 8) != 0;
    freshrule_night *night = &g_month.night;
    memset(night, 0, sizeof *night);
    night->fresh = build_of(g_month.fresh, g_month.kind == FRESH_IS_RED);
    night->stored = build_of(g_month.stored, g_month.kind == STORED_IS_RED);
    night->fresh_verdict = g_month.kind == FRESH_IS_RED ? BUILDASK_RED : BUILDASK_GREEN;
    if (!answered) night->fresh_verdict = BUILDASK_MACHINE_FAULT;
    night->oldest_answer = g_month.number;
    return answered;
}

static void judge(void) {
    freshrule_night *night = &g_month.night;
    freshrule_judge(&g_month.past, night, &g_result);
    while (g_result.verdict == FRESHRULE_ASK_AGAIN && night->run_count < FRESHRULE_RUNS) {
        night->runs[night->run_count] = (freshrule_list){&g_month.fresh[g_month.target - 1], 1};
        night->run_count++;
        freshrule_judge(&g_month.past, night, &g_result);
    }
    g_month.past = g_result.next;
}

static bool holds(const freshrule_row *row, const freshrule_proof *proof) {
    return proof->engine.bytes[0] == 5 && proof->answer >= row->first && proof->answer <= row->last;
}

static void withdraw(ctest_t *test) {
    freshrule_row row = freshrule_concerned(&g_result.doubt, g_month.proofs, g_month.proof_count);
    uint32_t kept = 0;
    uint32_t left_over = 0;
    for (uint32_t index = 0; index < g_month.proof_count; index++) {
        const freshrule_proof *proof = &g_month.proofs[index];
        if (holds(&row, proof)) continue;
        if (proof->engine.bytes[0] == 5 && proof->answer >= g_month.bad_from) left_over++;
        g_month.proofs[kept] = *proof;
        kept++;
    }
    CHECK_EQ_U64(test, left_over, 0);
    CHECK_EQ_U64(test, row.last, g_month.number);
    CHECK_EQ_U64(test, row.count, g_month.proof_count - kept);
    g_month.proof_count = kept;
}

static void check_night(ctest_t *test, bool answered) {
    if (!answered) {
        CHECK_EQ_U64(test, g_result.verdict, FRESHRULE_NOT_DONE);
        g_tally.not_done++;
        return;
    }
    if (g_month.kind == 0) {
        CHECK_EQ_U64(test, g_result.verdict, FRESHRULE_SAME);
        g_tally.same++;
        return;
    }
    CHECK_EQ_U64(test, g_result.verdict, FRESHRULE_DIFFERS);
    CHECK_EQ_U64(test, g_month.night.run_count, 3);
    CHECK_EQ_U64(test, g_result.differences[0].target, g_month.target);
    withdraw(test);
    g_month.kind = 0;
    g_tally.found++;
}

static void live_a_month(ctest_t *test) {
    memset(&g_month, 0, sizeof g_month);
    for (uint32_t day = 0; day < DAYS; day++) {
        bool answered;
        some_answers();
        plant();
        some_answers();
        answer(5);
        answered = ask();
        judge();
        check_night(test, answered);
    }
    if (g_month.kind != 0) g_tally.planted--;
}

static void t_a_hundred_months_each_fault_is_found_on_the_next_night(ctest_t *test) {
    memset(&g_tally, 0, sizeof g_tally);
    simrng_seed(&g_random, SEED);
    for (uint32_t index = 0; index < MONTHS; index++) live_a_month(test);
    CHECK_EQ_U64(test, g_tally.found, g_tally.planted);
    CHECK(test, g_tally.planted > 400);
    CHECK(test, g_tally.same > 0);
    CHECK(test, g_tally.not_done > 0);
}

CTEST_SUITE("freshrule_month", {"a_hundred_months_each_fault_is_found_on_the_next_night", t_a_hundred_months_each_fault_is_found_on_the_next_night})
