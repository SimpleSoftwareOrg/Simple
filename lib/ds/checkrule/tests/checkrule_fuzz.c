#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/checkrule/checkrule.h"

enum { MOVES = 4, FEW = 6, GROUPS = 11, MANY = 3000, DAYS = 70, WAITS = 2000, PER_EDIT = 1000 };

typedef struct fuzz_input {
    uint64_t wait_ms;
    uint64_t yes;
    uint64_t proof;
    uint32_t runs;
    uint32_t wait_timed;
    uint32_t asked_runs;
    uint32_t back_runs;
    uint32_t first_day;
    uint32_t catches;
    uint32_t false_alarms;
    uint32_t unsteady;
    uint32_t chance;
    uint32_t state;
    uint32_t group;
    uint32_t stage;
    uint32_t today;
    uint32_t moves[MOVES];
    uint32_t move_count;
    uint32_t misses;
    uint32_t reds_drawn;
    uint32_t reds_before_good;
    uint32_t share;
    uint32_t bits;
} fuzz_input;

static fuzz_input g_input;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static void bring_figures_near(void) {
    g_input.runs %= MANY;
    g_input.asked_runs %= MANY;
    g_input.back_runs = g_input.bits / 2 % 2 == 0 ? 0 : g_input.back_runs % MANY;
    g_input.first_day %= DAYS;
    g_input.catches %= DAYS;
    g_input.false_alarms %= FEW;
    g_input.unsteady %= FEW;
    g_input.chance %= WAITS * 6;
    g_input.wait_timed = g_input.bits / 8 % 4 == 0 ? g_input.runs : g_input.wait_timed % (g_input.runs + 1);
    g_input.wait_ms = (uint64_t)g_input.wait_timed * (g_input.wait_ms % WAITS);
}

static void bring_facts_near(void) {
    g_input.state %= FEW;
    g_input.stage %= FEW;
    g_input.group = g_input.bits / 4 % 2 == 0 ? CHECKRULE_NO_GROUP : g_input.group % GROUPS;
    g_input.today %= DAYS * 2;
    for (uint32_t index = 0; index < MOVES; index++) g_input.moves[index] %= DAYS * 2;
    g_input.misses %= 2;
    g_input.reds_drawn %= 2;
    g_input.reds_before_good %= 2;
    g_input.share %= PER_EDIT + 2;
    g_input.yes %= 2;
    g_input.proof %= 2;
}

static bool passed_a_look(void) {
    bool passed = false;
    uint64_t runs = g_input.runs;
    uint64_t back = g_input.back_runs;
    uint64_t asked = g_input.asked_runs;
    uint64_t whole = runs > back ? (runs - back) / 1200 * 1200 : 0;
    if (runs < back + 300) return false;
    passed = asked < back + 300 || (runs >= back + 600 && asked < back + 600);
    return passed || (whole != 0 && asked < back + whole);
}

static bool week_has_room(void) {
    uint32_t recent = 0;
    for (uint32_t index = 0; index < g_input.move_count; index++) {
        uint64_t free_on = (uint64_t)g_input.moves[index] + 7;
        recent += g_input.today < free_on ? 1u : 0u;
    }
    return recent < 2;
}

static bool old_enough(uint32_t days) {
    return g_input.runs != 0 && g_input.today >= (uint64_t)g_input.first_day + days;
}

static bool waits_long(void) {
    return g_input.wait_timed != 0 && g_input.wait_ms >= (uint64_t)g_input.wait_timed * 1000;
}

static bool earns_rare(void) {
    bool ready = g_input.group == 1 && g_input.stage == 4 && g_input.share != 0 && g_input.share <= PER_EDIT;
    bool quiet = g_input.chance != 0 && g_input.chance <= 10000;
    return ready && quiet && waits_long() && old_enough(30) && passed_a_look() && week_has_room();
}

static bool earns_always(void) {
    uint64_t wrong = (uint64_t)g_input.false_alarms + g_input.unsteady;
    uint64_t reds = wrong + g_input.catches;
    return (reds >= 30 || old_enough(30)) && wrong * 10 <= reds;
}

static bool must_come_back(void) {
    bool slip = g_input.misses != 0 || g_input.reds_drawn != 0 || g_input.reds_before_good != 0;
    return slip || g_input.group != 1 || g_input.share == 0 || g_input.share > PER_EDIT;
}

static bool may_go(void) {
    return g_input.yes != 0 && g_input.proof != 0 && g_input.stage >= 2 && g_input.stage <= 4;
}

static uint32_t state_by_figures(void) {
    if (g_input.state == 1) return earns_always() ? 2 : 1;
    if (g_input.state == 2) return earns_rare() ? 3 : 2;
    return 3;
}

static uint32_t expected_state(void) {
    if (g_input.state == 4) return 4;
    if (g_input.state == 0 || g_input.state > 4) return 2;
    if (g_input.state == 3 && must_come_back()) return 2;
    return may_go() ? 4 : state_by_figures();
}

static void check_answer(const checkrule_answer *answer) {
    static const uint32_t shares[5] = {0, PER_EDIT, PER_EDIT, 0, 0};
    uint32_t state = expected_state();
    require((uint32_t)answer->state == state);
    require(answer->moves == (g_input.state != state));
    require(answer->share == (state == 3 ? g_input.share : shares[state]));
    require(state != 3 || answer->share != 0);
    require(answer->reason >= CHECKRULE_QUIET && answer->reason <= CHECKRULE_GONE);
}

static checkrule_facts facts_of(void) {
    return (checkrule_facts){.state = (checkrule_state)g_input.state,
                             .group = (checkrule_group)g_input.group,
                             .stage = (checkrule_stage)g_input.stage,
                             .today = g_input.today,
                             .moves = g_input.moves,
                             .move_count = g_input.move_count,
                             .misses = g_input.misses,
                             .reds_drawn = g_input.reds_drawn,
                             .reds_before_good = g_input.reds_before_good,
                             .yes = g_input.yes,
                             .proof = g_input.proof};
}

static checkrule_figures figures_of(void) {
    return (checkrule_figures){.wait_ms = g_input.wait_ms,
                               .runs = g_input.runs,
                               .wait_timed = g_input.wait_timed,
                               .asked_runs = g_input.asked_runs,
                               .back_runs = g_input.back_runs,
                               .first_day = g_input.first_day,
                               .catches = g_input.catches,
                               .false_alarms = g_input.false_alarms,
                               .unsteady = g_input.unsteady,
                               .chance = g_input.chance};
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    checkrule_limits limits = checkrule_usual();
    checkrule_figures figures = {0};
    checkrule_facts facts = {0};
    checkrule_answer answer = {0};
    memset(&g_input, 0, sizeof g_input);
    memcpy(&g_input, data, size < sizeof g_input ? size : sizeof g_input);
    g_input.move_count %= MOVES + 1;
    if (g_input.bits % 2 == 0) bring_figures_near();
    if (g_input.bits % 2 == 0) bring_facts_near();
    limits.start_share = g_input.share;
    figures = figures_of();
    facts = facts_of();
    answer = checkrule_next(&figures, &facts, &limits);
    check_answer(&answer);
    return 0;
}
