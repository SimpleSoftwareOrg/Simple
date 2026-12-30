#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/dayplan/tests/dayplan_kit.h"
#include "lib/sim/simrng/simrng.h"

enum { DAYS = 2000, SEED = 1223, STATES = 5, HOLDERS = 4, OFTEN = 500, PRIME = 7919 };

typedef struct random_day {
    simrng_t random;
    dayplan_work works[DAYPLAN_KIT_WORKS];
    dayplan_question question;
    dayplan_answer plain;
    uint32_t held[HOLDERS];
} random_day;

static random_day g_random;

static uint32_t below(uint32_t most) {
    return simrng_below(&g_random.random, most) & UINT32_MAX;
}

static uint32_t figure(void) {
    bool known = below(8) != 0;
    uint32_t drawn = below(8);
    return known ? drawn : DAYPLAN_NO_FORECAST;
}

static void draw_work(dayplan_work *work) {
    static const dayplan_state states[STATES] = {DAYPLAN_WAITING, DAYPLAN_WAITING, DAYPLAN_WAITING, DAYPLAN_RUNNING, DAYPLAN_FOR_PERSON};
    work->state = states[below(STATES)];
    work->runs_left = below(4);
    work->run_ms = figure();
    work->agent_ms = figure();
    work->ran_ms = below(10);
}

static void draw_day(void) {
    g_random.question.works = g_random.works;
    g_random.question.count = below(DAYPLAN_KIT_WORKS + 1);
    g_random.question.free_places = below(4);
    g_random.question.now_ms = below(20);
    g_random.question.agent_left_ms = below(40);
    g_random.question.reset_ms = below(60);
    for (uint32_t index = 0; index < g_random.question.count; index++) draw_work(&g_random.works[index]);
}

static void t_every_day_agrees_with_a_walk_through_each_millisecond(ctest_t *test) {
    const dayplan_answer *plain = &g_random.plain;
    simrng_seed(&g_random.random, SEED);
    for (uint32_t day = 0; day < DAYS; day++) {
        draw_day();
        dayplan_kit_plain(&g_random.question, &g_random.plain);
        CHECK_EQ_U64(test, dayplan_kit_equal_rows(dayplan_kit_ask(&g_random.question), plain->rows, plain->count), plain->count);
        for (uint32_t place = 0; place < plain->count; place++) g_random.held[plain->rows[place].held_by]++;
    }
    for (uint32_t holder = 0; holder < HOLDERS; holder++) CHECK(test, g_random.held[holder] >= OFTEN);
}

static void t_the_same_input_gives_the_same_rows(ctest_t *test) {
    static dayplan_work works[DAYPLAN_WORKS];
    static dayplan_table table;
    static dayplan_answer again;
    const dayplan_question question = {works, DAYPLAN_WORKS, 48, 1000, 3000, 50000};
    const dayplan_row first[] = {{1000, 1001, 0, 1, DAYPLAN_NOTHING}, {50000, 65840, 1, 2, DAYPLAN_ACCOUNT}};
    const dayplan_row last[] = {{1000, 191059, 8, 3, DAYPLAN_NOTHING}, {50000, 121272, 9, 1, DAYPLAN_ACCOUNT}};
    for (uint32_t index = 0; index < DAYPLAN_WORKS; index++) {
        works[index] = dayplan_kit_work(1 + index % 3, 1 + index * PRIME % 100000, index * 31 % 1000);
        if (index % 8 == 0) works[index].state = DAYPLAN_RUNNING;
    }
    CHECK(test, dayplan_lay(&table, &question, &again));
    CHECK_EQ_U64(test, again.count, DAYPLAN_ROWS);
    CHECK_EQ_U64(test, dayplan_kit_equal_rows(dayplan_kit_ask(&question), again.rows, DAYPLAN_ROWS), DAYPLAN_ROWS);
    for (uint32_t place = 0; place < 2; place++) {
        CHECK(test, dayplan_kit_same_row(&again.rows[place], &first[place]));
        CHECK(test, dayplan_kit_same_row(&again.rows[place + 8], &last[place]));
    }
}

CTEST_SUITE("dayplan_random",
            {"every_day_agrees_with_a_walk_through_each_millisecond", t_every_day_agrees_with_a_walk_through_each_millisecond},
            {"the_same_input_gives_the_same_rows", t_the_same_input_gives_the_same_rows})
