#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/edge/sessioncheck/tests/sessioncheck_kit.h"

enum { REQUESTS = 1000, KEPT_DAYS = 29 };

static void used_is_called_once_a_day(ctest_t *test) {
    sessioncheck_kit_world *world = sessioncheck_kit_fresh();
    int64_t start = sessioncheck_kit_now() + sessioncheck_kit_day();
    world->moves_end = true;
    for (int64_t index = 0; index < REQUESTS; index++) {
        world->request.now_us = start + index * (sessioncheck_kit_day() / REQUESTS);
        CHECK(test, sessioncheck_kit_reads(world, "$"));
        CHECK_EQ_U64(test, world->used_calls, 1);
    }
    CHECK_EQ_U64(test, world->used_session, SESSIONCHECK_KIT_SESSION_ANNA);
    world->request.now_us = start + sessioncheck_kit_day();
    CHECK(test, sessioncheck_kit_reads(world, "$"));
    CHECK_EQ_U64(test, world->used_calls, 2);
}

static void a_day_is_over_at_exactly_one_day(ctest_t *test) {
    sessioncheck_kit_world *world = sessioncheck_kit_fresh();
    world->request.now_us = sessioncheck_kit_now() + sessioncheck_kit_day() - 1;
    CHECK(test, sessioncheck_kit_reads(world, "$"));
    CHECK_EQ_U64(test, world->used_calls, 0);
    world->request.now_us++;
    CHECK(test, sessioncheck_kit_reads(world, "$"));
    CHECK_EQ_U64(test, world->used_calls, 1);
}

static void used_is_called_from_29_days_left(ctest_t *test) {
    sessioncheck_kit_world *world = sessioncheck_kit_fresh();
    world->sessions.rows[0].until_us = sessioncheck_kit_now() + KEPT_DAYS * sessioncheck_kit_day() + 1;
    CHECK(test, sessioncheck_kit_reads(world, "$"));
    CHECK_EQ_U64(test, world->used_calls, 0);
    world->sessions.rows[0].until_us--;
    CHECK(test, sessioncheck_kit_reads(world, "$"));
    CHECK_EQ_U64(test, world->used_calls, 1);
}

static void used_is_called_until_the_end_moves(ctest_t *test) {
    sessioncheck_kit_world *world = sessioncheck_kit_fresh();
    world->request.now_us = sessioncheck_kit_now() + sessioncheck_kit_day();
    CHECK(test, sessioncheck_kit_reads(world, "&"));
    CHECK(test, sessioncheck_kit_reads(world, "&"));
    CHECK_EQ_U64(test, world->used_calls, 2);
    CHECK_EQ_U64(test, world->used_session, SESSIONCHECK_KIT_SESSION_BORIS);
}

static void a_change_keeps_the_session_too(ctest_t *test) {
    sessioncheck_kit_world *world = sessioncheck_kit_fresh();
    world->request.now_us = sessioncheck_kit_now() + sessioncheck_kit_day();
    CHECK(test, sessioncheck_kit_writes(world, sessioncheck_kit_origin, "same-origin"));
    CHECK_EQ_U64(test, world->used_calls, 1);
}

static void who_opens_nothing_keeps_nothing(ctest_t *test) {
    sessioncheck_kit_world *world = sessioncheck_kit_fresh();
    world->request.now_us = sessioncheck_kit_now() + SESSIONCHECK_LIFE_DAYS * sessioncheck_kit_day();
    CHECK(test, !sessioncheck_kit_reads(world, "$"));
    world->request.now_us--;
    world->members.count = 0;
    CHECK(test, !sessioncheck_kit_reads(world, "$"));
    CHECK_EQ_U64(test, world->used_calls, 0);
}

CTEST_SUITE("sessioncheck_used",
    {"used_is_called_once_a_day", used_is_called_once_a_day},
    {"a_day_is_over_at_exactly_one_day", a_day_is_over_at_exactly_one_day},
    {"used_is_called_from_29_days_left", used_is_called_from_29_days_left},
    {"used_is_called_until_the_end_moves", used_is_called_until_the_end_moves},
    {"a_change_keeps_the_session_too", a_change_keeps_the_session_too},
    {"who_opens_nothing_keeps_nothing", who_opens_nothing_keeps_nothing})
