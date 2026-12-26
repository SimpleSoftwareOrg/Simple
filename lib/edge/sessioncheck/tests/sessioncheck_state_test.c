#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/edge/sessioncheck/tests/sessioncheck_kit.h"

static void refuse_anna(ctest_t *test, sessioncheck_kit_world *world) {
    CHECK(test, !sessioncheck_kit_reads(world, "$"));
    CHECK(test, sessioncheck_kit_nobody(world));
    CHECK_EQ_U64(test, world->used_calls, 0);
}

static void a_missing_part_of_the_setup_opens_nothing(ctest_t *test) {
    sessioncheck_kit_world *world = sessioncheck_kit_fresh();
    world->setup.sessions = NULL;
    refuse_anna(test, world);
    world = sessioncheck_kit_fresh();
    world->setup.members = NULL;
    refuse_anna(test, world);
    world = sessioncheck_kit_fresh();
    world->setup.used = NULL;
    refuse_anna(test, world);
}

static void rows_behind_the_count_open_nothing(ctest_t *test) {
    sessioncheck_kit_world *world = sessioncheck_kit_fresh();
    world->sessions.count = 0;
    refuse_anna(test, world);
    world = sessioncheck_kit_fresh();
    world->members.count = 0;
    refuse_anna(test, world);
}

static void a_count_above_the_room_opens_nothing(ctest_t *test) {
    sessioncheck_kit_world *world = sessioncheck_kit_fresh();
    world->sessions.count = PASSKEYS_SESSIONS_MOST + 1;
    refuse_anna(test, world);
    world = sessioncheck_kit_fresh();
    world->members.count = PEOPLE_MOST + 1;
    refuse_anna(test, world);
}

static void the_last_row_of_a_full_table_opens(ctest_t *test) {
    sessioncheck_kit_world *world = sessioncheck_kit_fresh();
    world->sessions.rows[PASSKEYS_SESSIONS_MOST - 1] = world->sessions.rows[0];
    world->sessions.rows[0].token_digest[0] = 0;
    world->sessions.count = PASSKEYS_SESSIONS_MOST;
    world->members.rows[PEOPLE_MOST - 1] = world->members.rows[0];
    world->members.rows[0].person = 0;
    world->members.count = PEOPLE_MOST;
    CHECK(test, sessioncheck_kit_reads(world, "$"));
    CHECK(test, world->person.member == &world->members.rows[PEOPLE_MOST - 1]);
}

static void an_address_longer_than_its_room_opens_nothing(ctest_t *test) {
    sessioncheck_kit_world *world = sessioncheck_kit_fresh();
    world->members.rows[0].address_bytes = PEOPLE_ADDRESS_HELD_MOST;
    CHECK(test, sessioncheck_kit_reads(world, "$"));
    CHECK_EQ_U64(test, world->person.address.len, PEOPLE_ADDRESS_HELD_MOST);
    world->members.rows[0].address_bytes++;
    refuse_anna(test, world);
}

CTEST_SUITE("sessioncheck_state",
    {"a_missing_part_of_the_setup_opens_nothing", a_missing_part_of_the_setup_opens_nothing},
    {"rows_behind_the_count_open_nothing", rows_behind_the_count_open_nothing},
    {"a_count_above_the_room_opens_nothing", a_count_above_the_room_opens_nothing},
    {"the_last_row_of_a_full_table_opens", the_last_row_of_a_full_table_opens},
    {"an_address_longer_than_its_room_opens_nothing", an_address_longer_than_its_room_opens_nothing})
