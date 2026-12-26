#include <stdbool.h>
#include <stddef.h>

#include "ctest/ctest.h"
#include "lib/edge/sessioncheck/tests/sessioncheck_kit.h"

static const char same_origin[] = "same-origin";

static void refuse_write(ctest_t *test, const char *origin, const char *fetch_site) {
    sessioncheck_kit_world *world = sessioncheck_kit_fresh();
    world->sessions.rows[0].until_us = sessioncheck_kit_now() + sessioncheck_kit_day();
    CHECK(test, !sessioncheck_kit_writes(world, origin, fetch_site));
    CHECK(test, sessioncheck_kit_nobody(world));
    CHECK_EQ_U64(test, world->used_calls, 0);
}

static void the_own_origin_can_change_something(ctest_t *test) {
    sessioncheck_kit_world *world = sessioncheck_kit_fresh();
    CHECK(test, sessioncheck_kit_writes(world, sessioncheck_kit_origin, same_origin));
    CHECK_EQ_U64(test, world->person.person, SESSIONCHECK_KIT_ANNA);
}

static void a_foreign_origin_cannot_change_anything(ctest_t *test) {
    refuse_write(test, "https://other.example", same_origin);
    refuse_write(test, "https://factory.example.other.example", same_origin);
    refuse_write(test, "https://factory.example:8443", same_origin);
    refuse_write(test, "http://factory.example", same_origin);
    refuse_write(test, "null", same_origin);
    refuse_write(test, "", same_origin);
    refuse_write(test, NULL, same_origin);
}

static void a_foreign_page_cannot_change_anything(ctest_t *test) {
    refuse_write(test, sessioncheck_kit_origin, "cross-site");
    refuse_write(test, sessioncheck_kit_origin, "same-site");
    refuse_write(test, sessioncheck_kit_origin, "none");
    refuse_write(test, sessioncheck_kit_origin, "");
    refuse_write(test, sessioncheck_kit_origin, NULL);
}

static void a_field_given_twice_cannot_change_anything(ctest_t *test) {
    sessioncheck_kit_world *world = sessioncheck_kit_fresh();
    CHECK(test, sessioncheck_kit_writes(world, sessioncheck_kit_origin, same_origin));
    world->request.origin.count = 2;
    CHECK(test, !sessioncheck_run(&world->setup, &world->request, &world->person));
    world->request.origin.count = 1;
    world->request.fetch_site.count = 2;
    CHECK(test, !sessioncheck_run(&world->setup, &world->request, &world->person));
    CHECK(test, sessioncheck_kit_nobody(world));
}

static void without_an_own_origin_nothing_changes(ctest_t *test) {
    sessioncheck_kit_world *world = sessioncheck_kit_fresh();
    world->setup.origin = (core_str_t){NULL, 0};
    CHECK(test, !sessioncheck_kit_writes(world, "", same_origin));
    CHECK(test, sessioncheck_kit_nobody(world));
    CHECK(test, sessioncheck_kit_reads(world, "$"));
}

static void reading_does_not_ask_for_the_origin(ctest_t *test) {
    sessioncheck_kit_world *world = sessioncheck_kit_fresh();
    CHECK(test, sessioncheck_kit_reads(world, "$"));
    world->request.origin = sessioncheck_kit_field("https://other.example");
    world->request.fetch_site = sessioncheck_kit_field("cross-site");
    CHECK(test, sessioncheck_kit_reads(world, "$"));
}

CTEST_SUITE("sessioncheck_origin",
    {"the_own_origin_can_change_something", the_own_origin_can_change_something},
    {"a_foreign_origin_cannot_change_anything", a_foreign_origin_cannot_change_anything},
    {"a_foreign_page_cannot_change_anything", a_foreign_page_cannot_change_anything},
    {"a_field_given_twice_cannot_change_anything", a_field_given_twice_cannot_change_anything},
    {"without_an_own_origin_nothing_changes", without_an_own_origin_nothing_changes},
    {"reading_does_not_ask_for_the_origin", reading_does_not_ask_for_the_origin})
