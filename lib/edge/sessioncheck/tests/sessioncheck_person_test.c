#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/edge/sessioncheck/tests/sessioncheck_kit.h"

static void refuse_anna(ctest_t *test, sessioncheck_kit_world *world) {
    CHECK(test, !sessioncheck_kit_reads(world, "$"));
    CHECK(test, sessioncheck_kit_nobody(world));
    CHECK_EQ_U64(test, world->used_calls, 0);
}

static void check_address(ctest_t *test, const sessioncheck_kit_world *world, const char *address) {
    CHECK_EQ_MEM(test, world->person.address.ptr, world->person.address.len, address, strlen(address));
}

static void a_good_session_gives_its_person(ctest_t *test) {
    sessioncheck_kit_world *world = sessioncheck_kit_fresh();
    CHECK(test, sessioncheck_kit_reads(world, "$"));
    CHECK_EQ_U64(test, world->person.person, SESSIONCHECK_KIT_ANNA);
    CHECK_EQ_U64(test, world->person.session, SESSIONCHECK_KIT_SESSION_ANNA);
    CHECK_EQ_U64(test, world->person.key, SESSIONCHECK_KIT_KEY_ANNA);
    CHECK_EQ_U64(test, world->person.kind, PASSKEYS_BROWSER);
    CHECK(test, world->person.member == &world->members.rows[0]);
    check_address(test, world, "anna@example.test");
}

static void another_session_gives_another_person(ctest_t *test) {
    sessioncheck_kit_world *world = sessioncheck_kit_fresh();
    CHECK(test, sessioncheck_kit_reads(world, "&"));
    CHECK_EQ_U64(test, world->person.person, SESSIONCHECK_KIT_BORIS);
    CHECK_EQ_U64(test, world->person.session, SESSIONCHECK_KIT_SESSION_BORIS);
    CHECK_EQ_U64(test, world->person.key, SESSIONCHECK_KIT_KEY_BORIS);
    CHECK_EQ_U64(test, world->person.kind, PASSKEYS_WINDOW);
    CHECK(test, world->person.member == &world->members.rows[1]);
    check_address(test, world, "boris@example.test");
}

static void a_session_of_a_removed_person_opens_nothing(ctest_t *test) {
    sessioncheck_kit_world *world = sessioncheck_kit_fresh();
    world->members.rows[0] = world->members.rows[1];
    world->members.count = 1;
    refuse_anna(test, world);
    CHECK(test, sessioncheck_kit_reads(world, "&"));
}

static void a_session_at_its_end_opens_nothing(ctest_t *test) {
    sessioncheck_kit_world *world = sessioncheck_kit_fresh();
    world->sessions.rows[0].until_us = sessioncheck_kit_now();
    refuse_anna(test, world);
    world->sessions.rows[0].until_us = sessioncheck_kit_now() - 1;
    refuse_anna(test, world);
    world->sessions.rows[0].until_us = sessioncheck_kit_now() + 1;
    CHECK(test, sessioncheck_kit_reads(world, "$"));
}

static void without_a_known_time_nobody_is_signed_in(ctest_t *test) {
    sessioncheck_kit_world *world = sessioncheck_kit_fresh();
    world->request.now_known = false;
    refuse_anna(test, world);
    world->request.now_known = true;
    world->request.now_us = 0;
    refuse_anna(test, world);
    world->request.now_us = INT64_MIN;
    refuse_anna(test, world);
    world->request.now_us = 1;
    CHECK(test, sessioncheck_kit_reads(world, "$"));
    world->request.now_us = sessioncheck_kit_now();
    CHECK(test, sessioncheck_kit_reads(world, "$"));
}

static void an_unknown_session_opens_nothing(ctest_t *test) {
    sessioncheck_kit_world *world = sessioncheck_kit_fresh();
    CHECK(test, !sessioncheck_kit_reads(world, "__Host-door=~"));
    CHECK(test, sessioncheck_kit_nobody(world));
}

static void every_bit_of_the_digest_counts(ctest_t *test) {
    sessioncheck_kit_world *world = sessioncheck_kit_fresh();
    for (uint32_t index = 0; index < PASSKEYS_DIGEST_BYTES; index++) {
        for (uint32_t bit = 1; bit < 256u; bit *= 2u) {
            world->sessions.rows[0].token_digest[index] ^= bit;
            refuse_anna(test, world);
            world->sessions.rows[0].token_digest[index] ^= bit;
        }
    }
    CHECK(test, sessioncheck_kit_reads(world, "$"));
}

CTEST_SUITE("sessioncheck_person",
    {"a_good_session_gives_its_person", a_good_session_gives_its_person},
    {"another_session_gives_another_person", another_session_gives_another_person},
    {"a_session_of_a_removed_person_opens_nothing", a_session_of_a_removed_person_opens_nothing},
    {"a_session_at_its_end_opens_nothing", a_session_at_its_end_opens_nothing},
    {"without_a_known_time_nobody_is_signed_in", without_a_known_time_nobody_is_signed_in},
    {"an_unknown_session_opens_nothing", an_unknown_session_opens_nothing},
    {"every_bit_of_the_digest_counts", every_bit_of_the_digest_counts})
