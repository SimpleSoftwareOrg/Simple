#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/rootplan/tests/walk.h"

enum { APP_A = 0, APP_B = 1, APP_C = 2, MORE_STARTS = 6 };

static walk_world world;

static void takes(const walk_step *steps, size_t count) {
    walk_begin(&world, true);
    for (size_t index = 0; index < count; index++) walk_take(&world, steps[index]);
}

static bool serves(uint8_t app) {
    if (world.process != WALK_RUNS) walk_start(&world);
    if (world.process == WALK_RUNS) walk_take(&world, WALK_LOOK);
    return world.fault == NULL && world.process == WALK_RUNS && world.serves == app;
}

static bool answer_is(rootanswer_state state, uint64_t number) {
    return world.plan.answer.state == state && world.plan.answer.number == number;
}

static void t_an_order_that_waits_is_taken_by_one_stop_and_start(ctest_t *test) {
    const walk_step steps[] = {WALK_ORDER_B, WALK_LOOK_LEFT};
    takes(steps, sizeof steps / sizeof steps[0]);
    CHECK(test, answer_is(ROOTANSWER_WAITS, 2) && world.serves == APP_A);
    CHECK(test, serves(APP_A) && answer_is(ROOTANSWER_WAITS, 2));
    walk_take(&world, WALK_STOP);
    CHECK(test, serves(APP_B) && answer_is(ROOTANSWER_SERVING, 2));
}

static void t_one_that_dies_at_that_start_is_refused_after_its_second_try(ctest_t *test) {
    const walk_step steps[] = {WALK_ORDER_B, WALK_CRASHES, WALK_LOOK_LEFT, WALK_STOP};
    takes(steps, sizeof steps / sizeof steps[0]);
    for (uint32_t start = 0; start < ROOTPLAN_TRIES; start++) {
        CHECK(test, serves(APP_B));
        walk_take(&world, WALK_CRASH);
    }
    for (uint32_t start = 0; start < MORE_STARTS; start++) {
        CHECK(test, serves(APP_A) && answer_is(ROOTANSWER_REFUSED, 2));
        walk_take(&world, WALK_STOP);
    }
}

static void t_a_newer_order_replaces_the_one_that_waits(ctest_t *test) {
    const walk_step steps[] = {WALK_ORDER_B, WALK_LOOK_LEFT, WALK_ORDER_C, WALK_LOOK_LEFT};
    takes(steps, sizeof steps / sizeof steps[0]);
    CHECK(test, answer_is(ROOTANSWER_WAITS, 3) && world.serves == APP_A);
    walk_take(&world, WALK_STOP);
    CHECK(test, serves(APP_C) && answer_is(ROOTANSWER_SERVING, 3));
}

static void t_a_newer_order_given_while_nobody_runs_replaces_it_too(ctest_t *test) {
    const walk_step steps[] = {WALK_ORDER_B, WALK_LOOK_LEFT, WALK_STOP, WALK_ORDER_C};
    takes(steps, sizeof steps / sizeof steps[0]);
    CHECK(test, serves(APP_C) && answer_is(ROOTANSWER_SERVING, 3));
}

static void t_a_way_back_that_waits_is_taken_by_the_next_start(ctest_t *test) {
    const walk_step steps[] = {WALK_ORDER_B, WALK_LOOK, WALK_ORDER_A, WALK_LOOK_LEFT};
    takes(steps, sizeof steps / sizeof steps[0]);
    CHECK(test, answer_is(ROOTANSWER_WAITS, 3) && world.serves == APP_B);
    CHECK(test, serves(APP_B) && answer_is(ROOTANSWER_WAITS, 3));
    walk_take(&world, WALK_STOP);
    CHECK(test, serves(APP_A) && answer_is(ROOTANSWER_KEPT, 3) && world.plan.answer.served[0] == '\0');
}

CTEST_SUITE("rootplan_waits",
            {"an_order_that_waits_is_taken_by_one_stop_and_start", t_an_order_that_waits_is_taken_by_one_stop_and_start},
            {"one_that_dies_at_that_start_is_refused_after_its_second_try", t_one_that_dies_at_that_start_is_refused_after_its_second_try},
            {"a_newer_order_replaces_the_one_that_waits", t_a_newer_order_replaces_the_one_that_waits},
            {"a_newer_order_given_while_nobody_runs_replaces_it_too", t_a_newer_order_given_while_nobody_runs_replaces_it_too},
            {"a_way_back_that_waits_is_taken_by_the_next_start", t_a_way_back_that_waits_is_taken_by_the_next_start})
