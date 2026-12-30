#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/costbook/tests/costbook_kit.h"
#include "lib/sim/simrng/simrng.h"

enum { ENDS = 10000, KINDS = 4, LAST = 16, ENOUGH = 3, SEED = 937, UNKNOWN_ONE_IN = 5, MOST = 1000000 };

typedef struct history {
    uint32_t values[ENDS];
    uint32_t count;
} history;

typedef struct summary {
    uint32_t count;
    uint32_t median;
    uint32_t highest;
} summary;

static history g_kind[KINDS][COSTBOOK_FIGURES];
static history g_class[COSTBOOK_FIGURES];
static simrng_t g_random;

static void remember(history *past, uint32_t value) {
    if (value == DEMAND_UNKNOWN) return;
    past->values[past->count] = value;
    past->count++;
}

static uint32_t rank_of(const uint32_t *last, uint32_t count, uint32_t at) {
    uint32_t rank = 0;
    for (uint32_t index = 0; index < count; index++) {
        if (last[index] < last[at] || (last[index] == last[at] && index < at)) rank++;
    }
    return rank;
}

static summary summary_of(const history *past) {
    summary result = {.count = past->count < LAST ? past->count : LAST, .median = DEMAND_UNKNOWN};
    const uint32_t *last = past->values + (past->count - result.count);
    uint32_t sorted[LAST] = {0};
    for (uint32_t index = 0; index < result.count; index++) sorted[rank_of(last, result.count, index)] = last[index];
    if (result.count == 0) return result;
    result.median = sorted[(result.count - 1) / 2];
    result.highest = sorted[result.count - 1];
    return result;
}

static demand random_demand(void) {
    uint32_t figures[COSTBOOK_ANSWERS];
    demand used;
    for (uint32_t index = 0; index < COSTBOOK_ANSWERS; index++) {
        bool unknown = simrng_below(&g_random, UNKNOWN_ONE_IN) == 0;
        figures[index] = unknown ? DEMAND_UNKNOWN : (uint32_t)simrng_below(&g_random, MOST);
    }
    memcpy(&used, figures, sizeof used);
    return used;
}

static void enter(uint32_t kind, const demand *used) {
    uint32_t figures[COSTBOOK_ANSWERS];
    memcpy(figures, used, sizeof figures);
    (void)kit_add_used(kind + 1, *used);
    for (uint32_t figure = 0; figure < COSTBOOK_FIGURES; figure++) {
        remember(&g_kind[kind][figure], figures[figure]);
        remember(&g_class[figure], figures[figure]);
    }
}

static uint32_t safe_wanted(uint32_t kind, uint32_t figure) {
    summary own = summary_of(&g_kind[kind][figure]);
    summary all = summary_of(&g_class[figure]);
    uint32_t highest = own.count < ENOUGH && all.highest > own.highest ? all.highest : own.highest;
    return all.count == 0 ? DEMAND_UNKNOWN : highest + KIT_MARGIN;
}

static uint32_t wrong_answers(uint32_t kind) {
    uint32_t figures[COSTBOOK_ANSWERS];
    kit_answer answer = costbook_kit_ask_kind(kind + 1);
    uint32_t wrong = 0;
    memcpy(figures, &answer.value, sizeof figures);
    for (uint32_t figure = 0; figure < COSTBOOK_FIGURES; figure++) {
        summary own = summary_of(&g_kind[kind][figure]);
        summary all = summary_of(&g_class[figure]);
        if (figures[figure] != (own.count == 0 ? all.median : own.median)) wrong++;
    }
    if (answer.value.safe_memory_kib != safe_wanted(kind, COSTBOOK_MEMORY)) wrong++;
    if (answer.value.safe_space_kib != safe_wanted(kind, COSTBOOK_SPACE)) wrong++;
    return wrong;
}

static void t_median_and_highest_agree_with_a_sorted_copy(ctest_t *test) {
    uint32_t wrong = 0;
    costbook_kit_begin(64);
    simrng_seed(&g_random, SEED);
    for (uint32_t index = 0; index < ENDS; index++) {
        demand used = random_demand();
        enter((uint32_t)simrng_below(&g_random, KINDS), &used);
        for (uint32_t kind = 0; kind < KINDS; kind++) wrong += wrong_answers(kind);
    }
    CHECK_EQ_U64(test, wrong, 0);
    CHECK_EQ_U64(test, kit_used_rows(), KINDS + 1);
}

CTEST_SUITE("costbook_sorted", {"median_and_highest_agree_with_a_sorted_copy", t_median_and_highest_agree_with_a_sorted_copy})
