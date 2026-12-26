#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/edge/dooradd/tests/dooradd_kit.h"

static const char ben[] = "{\"address\":\"ben@example.org\",\"name\":\"Ben B.\"}";
static const char ben_link[] = "{\"link\":\"https://door.example/door/add#AAECAwQFBgcICQoLDA0ODxAREhMUFRYXGBkaGxwdHh8\"}";

static dooradd_kit_world *owned(void) {
    dooradd_kit_world *world = dooradd_kit_fresh();
    dooradd_kit_random(world, 200);
    dooradd_kit_first_owner(world);
    dooradd_kit_random(world, 0);
    return world;
}

static uint16_t invite_address(dooradd_kit_world *world, core_str_t address) {
    static char body[DOORADD_KIT_BODY_ROOM];
    core_buf_t out;
    (void)core_buf_init(&out, body, sizeof body);
    core_buf_put_str(&out, core_str_from_cstr("{\"address\":\""));
    core_buf_put_str(&out, address);
    core_buf_put_str(&out, core_str_from_cstr("\"}"));
    return dooradd_kit_invite(world, 1, core_buf_cstr(&out));
}

static void only_an_owner_makes_an_invitation(ctest_t *test) {
    static const uint32_t others[] = {2, 9};
    dooradd_kit_world *world = owned();
    world->members.rows[1].person = 2;
    world->members.count = 2;
    (void)dooradd_kit_invite(world, 0, ben);
    CHECK(test, dooradd_kit_refused(world, DOORTALK_NOT_SIGNED_IN));
    for (size_t index = 0; index < 2; index++) {
        CHECK_EQ_U64(test, dooradd_kit_invite(world, others[index], ben), DOORTALK_MAY_NOT);
        CHECK(test, dooradd_kit_answered(world, "{\"text\":\"Only an owner can invite somebody.\"}"));
        CHECK_EQ_U64(test, world->memory.result.event_count, 0);
    }
    CHECK_EQ_U64(test, dooradd_kit_invite(world, 1, ben), DOORTALK_GOOD);
}

static void the_link_is_not_in_the_event(ctest_t *test) {
    dooradd_kit_world *world = owned();
    people_invite_made wanted = {.until_us = INT64_C(1767830400000000), .invite = 1, .by_person = 1, .address_bytes = 43,
                                 .name_bytes = 34, .digest_key = DOORADD_KIT_DIGEST_KEY, .held = PEOPLE_SEALED,
                                 .seal_version = 1, .key_sort = PEOPLE_KEY_OF_INVITATION};
    CHECK_EQ_U64(test, dooradd_kit_invite(world, 1, ben), DOORTALK_GOOD);
    CHECK(test, dooradd_kit_answered(world, ben_link) && world->memory.result.event_count == 1u);
    dooradd_kit_bytes("630dcd2966c4336691125448bbb25b4ff412a49c732db2c8abc1b8581bd710dd", wanted.code_digest);
    dooradd_kit_bytes("237cf538266be38fedd3192ad9662edd149d25ada36f6c5da5509629728ae498", wanted.address_digest);
    CHECK_EQ_MEM(test, dooradd_kit_event(world, 0, &people_invite_made_entry)->payload, sizeof wanted, &wanted, sizeof wanted);
    CHECK(test, !dooradd_kit_logged(world, (core_str_t){ben_link + 39, DOORTALK_TOKEN_SIGNS}));
    CHECK(test, !dooradd_kit_logged(world, (core_str_t){(const char *)world->random, sizeof world->random}));
    CHECK(test, world->memory.result.token[0] == '\0');
}

static void an_address_must_be_whole(ctest_t *test) {
    static const char *const broken[] = {"ben",     "@a.bg", "a@b",     "a@.bg",     "a@b.",   "a@b..c",       "a@@b.c",
                                         "a@b@c.d", "a b@c.d", "B <a@b.c>", "a@b.c,d@e.f", "a@b\xC3\xA9.c", "", "a@bc"};
    dooradd_kit_world *world = owned();
    for (size_t index = 0; index < sizeof broken / sizeof broken[0]; index++) {
        CHECK_EQ_U64(test, invite_address(world, core_str_from_cstr(broken[index])), DOORTALK_NOT_ACCEPTED);
        CHECK(test, dooradd_kit_refused(world, DOORTALK_NOT_ACCEPTED));
    }
    CHECK_EQ_U64(test, invite_address(world, core_str_from_cstr("a@b.c")), DOORTALK_GOOD);
    CHECK_EQ_U64(test, invite_address(world, core_str_from_cstr("  a@b.c ")), DOORTALK_GOOD);
}

static void how_long_an_address_may_be(ctest_t *test) {
    static char longest[PEOPLE_ADDRESS_MOST + 1];
    dooradd_kit_world *world = owned();
    memset(longest, 'a', sizeof longest);
    memcpy(longest, "a@b.", 4);
    CHECK_EQ_U64(test, invite_address(world, (core_str_t){longest, PEOPLE_ADDRESS_MOST}), DOORTALK_GOOD);
    CHECK_EQ_U64(test, invite_address(world, (core_str_t){longest, sizeof longest}), DOORTALK_NOT_ACCEPTED);
}

static uint16_t invite_named(size_t size) {
    static char body[DOORADD_KIT_BODY_ROOM];
    static char name[PEOPLE_NAME_MOST + 1];
    dooradd_kit_world *world = owned();
    core_buf_t out;
    memset(name, 'n', sizeof name);
    (void)core_buf_init(&out, body, sizeof body);
    core_buf_put_str(&out, core_str_from_cstr("{\"address\":\"ben@example.org\",\"name\":\""));
    core_buf_put(&out, name, size);
    core_buf_put_str(&out, core_str_from_cstr("\"}"));
    return dooradd_kit_invite(world, 1, core_buf_cstr(&out));
}

static void how_long_a_name_may_be(ctest_t *test) {
    CHECK_EQ_U64(test, invite_named(PEOPLE_NAME_MOST), DOORTALK_GOOD);
    CHECK_EQ_U64(test, invite_named(PEOPLE_NAME_MOST + 1), DOORTALK_NOT_ACCEPTED);
}

static void who_is_here_is_not_invited(ctest_t *test) {
    dooradd_kit_world *world = owned();
    (void)dooradd_kit_invite(world, 1, "{\"address\":\"ADA@example.org\"}");
    CHECK(test, dooradd_kit_refused(world, DOORTALK_CHANGED));
}

static uint16_t invite_number(dooradd_kit_world *world, uint8_t number) {
    char address[] = "aa@example.org";
    address[0] = (char)('a' + number / 26u);
    address[1] = (char)('a' + number % 26u);
    dooradd_kit_random(world, number);
    return invite_address(world, core_str_from_cstr(address));
}

static void thirty_two_are_open_at_most(ctest_t *test) {
    dooradd_kit_world *world = owned();
    people_invite_made made;
    for (uint8_t index = 0; index < PEOPLE_INVITES_MOST; index++) {
        CHECK_EQ_U64(test, invite_number(world, index), DOORTALK_GOOD);
        dooradd_kit_fold(world);
    }
    (void)invite_number(world, PEOPLE_INVITES_MOST);
    CHECK(test, dooradd_kit_refused(world, DOORTALK_TOO_MANY));
    CHECK_EQ_U64(test, invite_number(world, 3), DOORTALK_GOOD);
    memcpy(&made, dooradd_kit_event(world, 0, &people_invite_made_entry)->payload, sizeof made);
    CHECK_EQ_U64(test, made.invite, PEOPLE_INVITES_MOST + 1);
}

static void two_numbers_before_the_state_moves(ctest_t *test) {
    dooradd_kit_world *world = owned();
    people_invite_made made;
    for (uint8_t index = 1; index <= 2; index++) {
        CHECK_EQ_U64(test, invite_number(world, index), DOORTALK_GOOD);
        memcpy(&made, dooradd_kit_event(world, 0, &people_invite_made_entry)->payload, sizeof made);
        CHECK_EQ_U64(test, made.invite, index);
    }
}

static void what_makes_no_invitation(ctest_t *test) {
    dooradd_kit_world *world = owned();
    world->seal_fails = true;
    (void)dooradd_kit_invite(world, 1, ben);
    CHECK(test, dooradd_kit_refused(world, DOORTALK_NOT_NOW));
    world->seal_fails = false;
    world->version_moves = true;
    (void)dooradd_kit_invite(world, 1, ben);
    CHECK(test, dooradd_kit_refused(world, DOORTALK_NOT_NOW));
    world->version_moves = false;
    world->owners.digest_key++;
    (void)dooradd_kit_invite(world, 1, ben);
    CHECK(test, dooradd_kit_refused(world, DOORTALK_NOT_NOW));
    world->owners.digest_key--;
    world->invites.last = UINT32_MAX;
    (void)dooradd_kit_invite(world, 1, ben);
    CHECK(test, dooradd_kit_refused(world, DOORTALK_NOT_NOW));
    world->invites.last = 0;
    (void)dooradd_kit_invite(world, 1, "{\"address\":\"ben@example.org\",\"owner\":\"1\"}");
    CHECK(test, dooradd_kit_refused(world, DOORTALK_NOT_ACCEPTED));
    CHECK_EQ_U64(test, dooradd_kit_invite(world, 1, ben), DOORTALK_GOOD);
}

static void what_the_driver_must_give(ctest_t *test) {
    static char origin[DOORADD_ORIGIN_MOST + 1];
    dooradd_kit_world *world = owned();
    memset(origin, 'o', sizeof origin);
    world->setup.origin = (core_str_t){origin, sizeof origin};
    CHECK_EQ_U64(test, dooradd_kit_invite(world, 1, ben), DOORTALK_NOT_NOW);
    world->setup.origin.len = DOORADD_ORIGIN_MOST;
    CHECK_EQ_U64(test, dooradd_kit_invite(world, 1, ben), DOORTALK_GOOD);
    world->request.now_us = -1;
    CHECK_EQ_U64(test, dooradd_kit_invite(world, 1, ben), DOORTALK_NOT_NOW);
    world->request.now_us = dooradd_kit_now;
    world->setup.members = NULL;
    CHECK_EQ_U64(test, dooradd_kit_invite(world, 1, ben), DOORTALK_NOT_NOW);
    world->setup.members = &world->members;
    world->setup.seals.marks = NULL;
    CHECK_EQ_U64(test, dooradd_kit_invite(world, 1, ben), DOORTALK_NOT_NOW);
}

CTEST_SUITE("dooradd_invite",
    {"only_an_owner_makes_an_invitation", only_an_owner_makes_an_invitation},
    {"the_link_is_not_in_the_event", the_link_is_not_in_the_event},
    {"an_address_must_be_whole", an_address_must_be_whole},
    {"how_long_an_address_may_be", how_long_an_address_may_be},
    {"how_long_a_name_may_be", how_long_a_name_may_be},
    {"who_is_here_is_not_invited", who_is_here_is_not_invited},
    {"thirty_two_are_open_at_most", thirty_two_are_open_at_most},
    {"two_numbers_before_the_state_moves", two_numbers_before_the_state_moves},
    {"what_makes_no_invitation", what_makes_no_invitation},
    {"what_the_driver_must_give", what_the_driver_must_give})
