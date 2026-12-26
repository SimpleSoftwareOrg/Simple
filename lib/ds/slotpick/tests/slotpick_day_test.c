#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/slotpick/tests/slotpick_kit.h"
#include "lib/sim/simrng/simrng.h"

enum { SEED = 1134, DAY_S = 86400, MOST = 6, PROJECTS = 4, REASONS = SLOTPICK_TOO_MANY + 1 };

typedef struct day {
    simrng_t random;
    slotpick_kit_case given;
    uint64_t ends_s[SLOTPICK_SLOTS];
    uint32_t reasons[REASONS];
    uint32_t round;
} day;

static day g_day;

static uint32_t below(uint32_t most) {
    return simrng_below(&g_day.random, most) & UINT32_MAX;
}

static void draw_question(void) {
    slotpick_question *question = &g_day.given.question;
    uint32_t pick = below(10);
    question->project = pick < 6 ? SLOTPICK_KIT_NORTH : SLOTPICK_KIT_SOUTH;
    if (pick == 9) question->project = SLOTPICK_KIT_WEST;
    question->modes = below(4) == 0 ? 2 : 1;
    question->use = below(20) == 0 ? SLOTPICK_LANDING : SLOTPICK_LOOK;
    question->room = g_day.given.count < MOST;
    g_day.round++;
    question->tree = slotpick_kit_digest(0);
    memcpy(question->tree.bytes, &g_day.round, sizeof g_day.round);
}

static void draw_differences(void) {
    slotpick_question *question = &g_day.given.question;
    for (uint32_t index = 0; index < SLOTPICK_SLOTS; index++) {
        uint32_t cost = below(40);
        bool own = index < g_day.given.count && g_day.given.slots[index].project == question->project;
        question->differ[index] = own ? cost + 1 : 5000 + cost;
    }
}

static void end_builds(void) {
    for (uint32_t index = 0; index < g_day.given.count; index++) {
        slotpick_slot *slot = &g_day.given.slots[index];
        if (!slot->busy || g_day.ends_s[index] > g_day.given.question.now_s) continue;
        slot->busy = false;
        slot->used_s = g_day.ends_s[index];
    }
}

static void begin_build(const slotpick_answer *answer) {
    const slotpick_question *question = &g_day.given.question;
    uint32_t index = answer->kind == SLOTPICK_NEW ? g_day.given.count : answer->slot;
    slotpick_slot *slot = &g_day.given.slots[index];
    if (answer->kind == SLOTPICK_NEW) slot = slotpick_kit_add(&g_day.given, SLOTPICK_KIT_NOBODY, 0);
    slot->project = question->project;
    slot->modes = question->modes;
    slot->tree = question->tree;
    slot->busy = true;
    g_day.ends_s[index] = question->now_s + (answer->reason == SLOTPICK_OWN_PROJECT ? 20 + 2 * question->differ[index] : 240);
}

static void mark_projects(bool projects[PROJECTS], uint64_t kept_s) {
    for (uint32_t index = 0; index < g_day.given.count; index++) {
        const slotpick_slot *slot = &g_day.given.slots[index];
        if (slot->busy || g_day.given.question.now_s - slot->used_s < kept_s) projects[slot->project] = true;
    }
}

static void ask(ctest_t *test) {
    bool before[PROJECTS] = {false};
    bool after[PROJECTS] = {false};
    slotpick_answer answer = slotpick_kit_ask(&g_day.given);
    mark_projects(before, SLOTPICK_KEEP_S);
    g_day.reasons[answer.reason]++;
    if (answer.kind != SLOTPICK_WAIT && answer.reason != SLOTPICK_FOR_LANDING) begin_build(&answer);
    mark_projects(after, UINT64_MAX);
    for (uint32_t project = 0; project < PROJECTS; project++) CHECK(test, after[project] || !before[project]);
}

static void t_a_day_with_three_projects(ctest_t *test) {
    slotpick_kit_begin(&g_day.given);
    simrng_seed(&g_day.random, SEED);
    g_day.given.question.now_s = 1 + below(60);
    while (g_day.given.question.now_s < DAY_S) {
        draw_question();
        end_builds();
        draw_differences();
        ask(test);
        g_day.given.question.now_s += 1 + below(60);
    }
    CHECK_EQ_U64(test, g_day.reasons[SLOTPICK_FOR_LANDING], 145);
    CHECK_EQ_U64(test, g_day.reasons[SLOTPICK_OWN_PROJECT], 1376);
    CHECK_EQ_U64(test, g_day.reasons[SLOTPICK_OTHER_MODES], 542);
    CHECK_EQ_U64(test, g_day.reasons[SLOTPICK_OTHER_PROJECT], 313);
    CHECK_EQ_U64(test, g_day.reasons[SLOTPICK_NO_WARM_ONE], 6);
    CHECK_EQ_U64(test, g_day.reasons[SLOTPICK_KEPT_FOR_OTHERS] + g_day.reasons[SLOTPICK_ALL_BUSY], 458);
    CHECK_EQ_U64(test, g_day.round, 2840);
}

CTEST_SUITE("slotpick_day", {"a_day_with_three_projects", t_a_day_with_three_projects})
