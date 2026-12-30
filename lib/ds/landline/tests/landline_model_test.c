#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/landline/landline.h"
#include "lib/ds/landline/tests/landline_model.h"

enum { STEPS = 10000, SEEDS = 8, SHIFT_FIRST = 13, SHIFT_SECOND = 7, SHIFT_THIRD = 17, DRAW_SHIFT = 8, ENOUGH = 100 };
enum { KINDS = LANDLINE_PUT_FIRST + 1, CHECKS = 20, CHANGES = 90, RARELY = 12, CLASSES = 4, OFTEN = 3, FIRST_SEED = 1812 };

static const landline_kind draws[] = {
    LANDLINE_JOINED,        LANDLINE_JOINED,       LANDLINE_JOINED,         LANDLINE_JOINED,          LANDLINE_JOINED,
    LANDLINE_JOINED,        LANDLINE_JOINED,       LANDLINE_JOINED,         LANDLINE_LEFT,            LANDLINE_LEFT,
    LANDLINE_LANDING,       LANDLINE_LANDING,      LANDLINE_LANDED,         LANDLINE_LANDED,          LANDLINE_LANDING_REFUSED,
    LANDLINE_MAIN_RED,      LANDLINE_MAIN_GREEN,   LANDLINE_LANDING_REFUSED, LANDLINE_BUILD_STARTED,  LANDLINE_BUILD_STARTED,
    LANDLINE_BUILD_STARTED, LANDLINE_BUILD_ENDED,  LANDLINE_BUILD_ENDED,    LANDLINE_BUILD_ENDED,     LANDLINE_HELD,
    LANDLINE_HELD,          LANDLINE_PUT_FIRST,    LANDLINE_PUT_FIRST,      LANDLINE_PUT_FIRST,       LANDLINE_PUT_FIRST,
};

static landline g_line;
static landline g_before;
static landline_model g_model;
static uint64_t g_seed;
static uint32_t g_applied[KINDS];
static uint32_t g_tried;
static uint32_t g_behind_tried;

static uint32_t draw(uint32_t range) {
    g_seed ^= g_seed << SHIFT_FIRST;
    g_seed ^= g_seed >> SHIFT_SECOND;
    g_seed ^= g_seed << SHIFT_THIRD;
    return (g_seed >> DRAW_SHIFT) % range;
}

static uint32_t draw_seat(void) {
    if (g_line.count == 0 || draw(RARELY) == 0) return draw(g_line.newest_seat + 2u);
    return g_line.changes[draw(g_line.count)].seat;
}

static uint32_t draw_depth(landline_kind kind) {
    if ((kind == LANDLINE_LANDED || kind == LANDLINE_LANDING_REFUSED) && draw(CLASSES) != 0) return g_line.landing;
    if (kind == LANDLINE_BUILD_STARTED && draw(CLASSES) != 0) return draw(landline_waiting(&g_line) / 2u + 1u);
    return draw(landline_waiting(&g_line) + 2u);
}

static uint32_t draw_build(landline_kind kind) {
    if (kind == LANDLINE_BUILD_STARTED) return g_line.newest_build + (draw(RARELY) == 0 ? 0u : 1u);
    return g_line.builds[draw(LANDLINE_BUILDS)].number;
}

static landline_fact draw_fact(void) {
    landline_fact fact = {.kind = draws[draw(sizeof draws / sizeof draws[0])]};
    if (draw(LANDLINE_CHANGES) == 0) fact.kind = LANDLINE_MAIN_MOVED;
    fact.seat = fact.kind == LANDLINE_JOINED ? g_line.newest_seat + draw(CLASSES) : draw_seat();
    fact.other_seat = draw_seat();
    fact.change = draw(CHANGES);
    fact.repair = draw(OFTEN) == 0 ? draw(CLASSES) & UINT16_MAX : 0;
    fact.alone = draw(CLASSES) == 0;
    fact.depth = draw_depth(fact.kind);
    fact.digest = landline_digest(&g_line, fact.depth);
    fact.main_number = g_line.main_number + draw(CLASSES);
    fact.check = draw(CHECKS);
    fact.build = draw_build(fact.kind);
    fact.how = (landline_how)draw(LANDLINE_VOID + 2u);
    return fact;
}

static bool step(void) {
    landline_fact fact = draw_fact();
    uint32_t tried = landline_model_tried(&g_model);
    landline_rc answer;
    memcpy(&g_before, &g_line, sizeof g_before);
    answer = landline_apply(&g_line, &fact);
    if (answer != landline_model_apply(&g_model, &fact) || !landline_model_agrees(&g_model, &g_line)) return false;
    if (answer == LANDLINE_IS_TRIED) g_tried++;
    if (answer != LANDLINE_APPLIED) return memcmp(&g_line, &g_before, sizeof g_line) == 0;
    g_applied[fact.kind]++;
    if (fact.kind == LANDLINE_PUT_FIRST && tried != 0) g_behind_tried++;
    return true;
}

static void t_ten_thousand_drawn_steps_give_the_line_of_a_slow_model(ctest_t *test) {
    memset(g_applied, 0, sizeof g_applied);
    for (uint32_t seed = 0; seed < SEEDS; seed++) {
        uint32_t good = 0;
        g_seed = FIRST_SEED + seed;
        memset(&g_line, 0, sizeof g_line);
        memset(&g_model, 0, sizeof g_model);
        while (good < STEPS && step()) good++;
        CHECK_EQ_U64(test, good, STEPS);
    }
    for (uint32_t kind = LANDLINE_JOINED; kind < KINDS; kind++) CHECK(test, kind == LANDLINE_RED_CLEARED || g_applied[kind] > ENOUGH);
    CHECK(test, g_tried > ENOUGH);
    CHECK(test, g_behind_tried > ENOUGH);
}

CTEST_SUITE("landline_model",
            {"ten_thousand_drawn_steps_give_the_line_of_a_slow_model", t_ten_thousand_drawn_steps_give_the_line_of_a_slow_model})
