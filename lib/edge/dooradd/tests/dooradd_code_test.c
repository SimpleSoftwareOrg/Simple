#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/edge/dooradd/tests/dooradd_kit.h"

enum { MINUTES = 60000000, CODE_LIFE = 10 * MINUTES };

static const char first_signs[] = "222J62S6";

static dooradd_kit_world *coded(void) {
    dooradd_kit_world *world = dooradd_kit_fresh();
    (void)dooradd_kit_code(world, NULL);
    return world;
}

static dooradd_kit_world *owned(void) {
    dooradd_kit_world *world = dooradd_kit_fresh();
    dooradd_kit_first_owner(world);
    dooradd_kit_random(world, 40);
    return world;
}

static uint16_t come(dooradd_kit_world *world, const char *address, size_t phone) {
    uint16_t status = dooradd_kit_begin_code(world, address, world->signs);
    if (status != DOORTALK_GOOD) {
        return status;
    }
    (void)dooradd_kit_make(world, phone, PASSKEYSIM_NO_FAULT);
    return dooradd_kit_finish(world, "Laptop");
}

static bool answer_has(const dooradd_kit_world *world, const char *words) {
    core_str_t answer = {world->memory.result.answer, world->memory.result.answer_bytes};
    return core_str_find(answer, core_str_from_cstr(words)) != CORE_NPOS;
}

static void the_signs_of_a_code(ctest_t *test) {
    static const uint8_t bytes[][5] = {{0, 1, 2, 3, 4}, {0}, {255, 255, 255, 255, 255}, {0x91, 0x2C, 0x05, 0xD8, 0xF7}};
    static const char *const wanted[] = {first_signs, "22222222", "ZZZZZZZZ", "L6Q2DQ9R"};
    dooradd_kit_world *world = dooradd_kit_fresh();
    for (size_t index = 0; index < 4; index++) {
        memcpy(world->random, bytes[index], sizeof bytes[index]);
        CHECK_EQ_U64(test, dooradd_kit_code(world, NULL), DOORADD_CODE_MADE);
        CHECK_EQ_STR(test, world->signs, wanted[index]);
    }
}

static void a_mail_address_alone_opens_nothing(ctest_t *test) {
    static const char *const wrong[] = {"", "222J62S", "222J62S62", "22222223", "222J62S7"};
    dooradd_kit_world *world = dooradd_kit_fresh();
    CHECK_EQ_U64(test, dooradd_kit_begin_code(world, dooradd_kit_ada, "22222222"), DOORTALK_NOT_ACCEPTED);
    CHECK_EQ_U64(test, dooradd_kit_begin_code(world, dooradd_kit_ada, ""), DOORTALK_NOT_ACCEPTED);
    for (size_t index = 0; index < sizeof wrong / sizeof wrong[0]; index++) {
        world = coded();
        (void)dooradd_kit_begin_code(world, dooradd_kit_ada, wrong[index]);
        CHECK(test, dooradd_kit_refused(world, DOORTALK_NOT_ACCEPTED) && world->memory.table.count == 0u);
        CHECK_EQ_U64(test, world->memory.code.wrong, 1);
    }
}

static void other_bodies_open_nothing(ctest_t *test) {
    static const char *const bodies[] = {
        "{\"way\":\"code\",\"address\":\"ada@example.org\"}", "{\"way\":\"code\",\"code\":\"222J62S6\"}",
        "{\"way\":\"mail\",\"address\":\"ada@example.org\",\"code\":\"222J62S6\"}",
        "{\"address\":\"ada@example.org\",\"code\":\"222J62S6\"}",
        "{\"way\":\"code\",\"address\":\"ada@example.org\",\"code\":\"222J62S6\",\"act\":1}",
        "{\"way\":\"code\",\"address\":\"ada@example.org\",\"act\":1}", "{\"way\":\"invite\",\"act\":1}",
        "{\"way\":\"invite\",\"code\":\"222J62S6\"}", "{\"way\":\"second\",\"code\":\"222J62S6\"}", "{}", "[]", ""};
    dooradd_kit_world *world = coded();
    for (size_t index = 0; index < sizeof bodies / sizeof bodies[0]; index++) {
        (void)dooradd_kit_begin(world, bodies[index]);
        CHECK(test, dooradd_kit_refused(world, DOORTALK_NOT_ACCEPTED) && world->memory.table.count == 0u);
    }
    CHECK_EQ_U64(test, world->memory.code.wrong, 0);
    CHECK_EQ_U64(test, come(world, dooradd_kit_ada, 0), DOORTALK_GOOD);
}

static void the_begin_of_the_first_owner(ctest_t *test) {
    dooradd_kit_world *world = coded();
    CHECK_EQ_U64(test, dooradd_kit_begin_code(world, " Ada@Example.org ", "222j62s6"), DOORTALK_GOOD);
    CHECK(test, dooradd_kit_answered(world, "{\"challenge\":\"AAECAwQFBgcICQoLDA0ODxAREhMUFRYXGBkaGxwdHh8\",\"rpId\":"
                                            "\"door.example\",\"user\":{\"id\":\"AAAAAQ\",\"name\":\"Ada@Example.org\"},"
                                            "\"exclude\":[]}"));
    CHECK(test, world->memory.result.event_count == 0u && world->memory.result.token[0] == '\0');
}

static void person_checked(ctest_t *test, const dooradd_kit_world *world) {
    const uint8_t *person = dooradd_kit_event(world, 0, &people_person_added_entry)->payload;
    const uint8_t *owner = dooradd_kit_event(world, 1, &people_owner_accepted_entry)->payload;
    people_owner_accepted first = {.person = 1, .how = PEOPLE_BY_CODE};
    people_person_added wanted = {.person = 1, .address_bytes = 43, .digest_key = DOORADD_KIT_DIGEST_KEY,
                                  .held = PEOPLE_SEALED, .seal_version = 1, .key_sort = PEOPLE_KEY_OF_PERSON};
    dooradd_kit_bytes("62a67d70a44f9da193023deceeefcaa5e1b819dc2595c9235ed90b21851fcf77", wanted.address_digest);
    CHECK_EQ_MEM(test, person, sizeof wanted, &wanted, sizeof wanted);
    CHECK_EQ_MEM(test, owner, sizeof first, &first, sizeof first);
}

static void passkey_checked(ctest_t *test, const dooradd_kit_world *world) {
    const uint8_t *payload = dooradd_kit_event(world, 2, &passkeys_added_entry)->payload;
    passkeys_added added;
    passkeys_added wanted = {.key = 1, .person = 1, .id_bytes = PASSKEYSIM_ID_BYTES, .name_bytes = 34,
                             .how = PASSKEYS_BY_CODE, .name_held = PASSKEYS_SEALED, .seal_version = 1};
    memcpy(&added, payload, sizeof added);
    memcpy(wanted.point_x, added.point_x, sizeof wanted.point_x);
    memcpy(wanted.point_y, added.point_y, sizeof wanted.point_y);
    wanted.counter = added.counter;
    wanted.flags = added.flags;
    CHECK_EQ_MEM(test, &added, sizeof added, &wanted, sizeof wanted);
    CHECK_EQ_MEM(test, payload + sizeof added, added.id_bytes, world->sent.id, sizeof world->sent.id);
}

static void the_first_owner_comes_in(ctest_t *test) {
    dooradd_kit_world *world = coded();
    passkeys_session_opened session;
    passkeys_session_opened wanted = {.until_us = INT64_C(1769817600000000), .session = 1, .person = 1, .key = 1,
                                      .kind = PASSKEYS_BROWSER};
    CHECK_EQ_U64(test, come(world, dooradd_kit_ada, 0), DOORTALK_GOOD);
    CHECK(test, world->memory.result.event_count == 4u && dooradd_kit_answered(world, "{}"));
    person_checked(test, world);
    passkey_checked(test, world);
    dooradd_kit_bytes("630dcd2966c4336691125448bbb25b4ff412a49c732db2c8abc1b8581bd710dd", wanted.token_digest);
    memcpy(&session, dooradd_kit_event(world, 3, &passkeys_session_opened_entry)->payload, sizeof session);
    CHECK_EQ_MEM(test, &session, sizeof session, &wanted, sizeof wanted);
    CHECK_EQ_U64(test, strlen(world->memory.result.token), DOORTALK_TOKEN_SIGNS);
    CHECK_EQ_U64(test, world->numbers.last_session, 1);
}

static uint16_t after_wrong(size_t wrong) {
    dooradd_kit_world *world = coded();
    for (size_t index = 0; index < wrong; index++) {
        world->browser[0] = index & UINT8_MAX;
        (void)dooradd_kit_begin_code(world, dooradd_kit_ada, "22222223");
    }
    world->browser[0] = UINT8_MAX;
    return dooradd_kit_begin_code(world, dooradd_kit_ada, first_signs);
}

static void five_wrong_codes_and_the_right_one_no_longer_works(ctest_t *test) {
    CHECK_EQ_U64(test, after_wrong(4), DOORTALK_GOOD);
    CHECK_EQ_U64(test, after_wrong(5), DOORTALK_NOT_ACCEPTED);
}

static void five_wrong_codes_end_a_begin_that_is_open(ctest_t *test) {
    dooradd_kit_world *world = coded();
    CHECK_EQ_U64(test, dooradd_kit_begin_code(world, dooradd_kit_ada, first_signs), DOORTALK_GOOD);
    (void)dooradd_kit_make(world, 0, PASSKEYSIM_NO_FAULT);
    for (size_t index = 0; index < DOORADD_CODE_TRIES; index++) {
        (void)dooradd_kit_begin_code(world, dooradd_kit_ada, "22222223");
    }
    (void)dooradd_kit_finish(world, "Laptop");
    CHECK(test, dooradd_kit_refused(world, DOORTALK_NOT_ACCEPTED));
}

static void an_address_that_is_not_listed(ctest_t *test) {
    dooradd_kit_world *world = coded();
    for (size_t index = 0; index < DOORADD_CODE_TRIES; index++) {
        CHECK_EQ_U64(test, dooradd_kit_begin_code(world, dooradd_kit_ben, first_signs), DOORTALK_NOT_ACCEPTED);
    }
    CHECK_EQ_U64(test, dooradd_kit_begin_code(world, dooradd_kit_ada, first_signs), DOORTALK_NOT_ACCEPTED);
}

static void without_the_key_of_the_digests_no_try_is_counted(ctest_t *test) {
    dooradd_kit_world *world = coded();
    world->owners.digest_key++;
    for (size_t index = 0; index < DOORADD_CODE_TRIES; index++) {
        (void)dooradd_kit_begin_code(world, dooradd_kit_ada, index % 2u == 0u ? first_signs : "22222223");
        CHECK(test, dooradd_kit_refused(world, DOORTALK_NOT_NOW) && world->memory.table.count == 0u);
    }
    CHECK_EQ_U64(test, world->memory.code.wrong, 0);
    CHECK_EQ_U64(test, dooradd_kit_begin_code(world, "", first_signs), DOORTALK_NOT_ACCEPTED);
    CHECK_EQ_U64(test, world->memory.code.wrong, 1);
    world->owners.digest_key--;
    CHECK_EQ_U64(test, come(world, dooradd_kit_ada, 0), DOORTALK_GOOD);
    dooradd_kit_fold(world);
    world->owners.digest_key++;
    CHECK_EQ_U64(test, dooradd_kit_code(world, dooradd_kit_ada), DOORADD_NOT_NOW);
    CHECK_EQ_STR(test, world->signs, "");
    CHECK_EQ_U64(test, dooradd_kit_code(world, "ada"), DOORADD_NO_SUCH_OWNER);
}

static uint16_t begun_at(int64_t later_us) {
    dooradd_kit_world *world = coded();
    world->request.now_us = dooradd_kit_now + later_us;
    return dooradd_kit_begin_code(world, dooradd_kit_ada, first_signs);
}

static void a_code_lives_ten_minutes(ctest_t *test) {
    dooradd_kit_world *world;
    CHECK_EQ_U64(test, begun_at(CODE_LIFE - 1), DOORTALK_GOOD);
    CHECK_EQ_U64(test, begun_at(CODE_LIFE), DOORTALK_NOT_ACCEPTED);
    CHECK_EQ_U64(test, begun_at(-1), DOORTALK_NOT_ACCEPTED);
    CHECK_EQ_U64(test, begun_at(CODE_LIFE - 1), DOORTALK_GOOD);
    world = dooradd_kit_fresh();
    (void)dooradd_kit_code(world, NULL);
    world->request.now_us = dooradd_kit_now + CODE_LIFE - 1;
    (void)dooradd_kit_begin_code(world, dooradd_kit_ada, first_signs);
    (void)dooradd_kit_make(world, 0, PASSKEYSIM_NO_FAULT);
    world->request.now_us++;
    (void)dooradd_kit_finish(world, "Laptop");
    CHECK(test, dooradd_kit_refused(world, DOORTALK_NOT_ACCEPTED));
}

static void a_new_code_ends_the_old_one(ctest_t *test) {
    static passkeysim_answer older;
    static passkeysim_answer newer;
    dooradd_kit_world *world = coded();
    people_person_added person;
    (void)dooradd_kit_begin_code(world, dooradd_kit_ada, first_signs);
    (void)dooradd_kit_make(world, 0, PASSKEYSIM_NO_FAULT);
    older = world->sent;
    dooradd_kit_random(world, 64);
    CHECK_EQ_U64(test, dooradd_kit_code(world, NULL), DOORADD_CODE_MADE);
    CHECK_EQ_U64(test, dooradd_kit_begin_code(world, dooradd_kit_ada, first_signs), DOORTALK_NOT_ACCEPTED);
    CHECK_EQ_U64(test, dooradd_kit_begin_code(world, dooradd_kit_ada, world->signs), DOORTALK_GOOD);
    (void)dooradd_kit_make(world, 1, PASSKEYSIM_NO_FAULT);
    newer = world->sent;
    world->sent = older;
    (void)dooradd_kit_finish(world, "Laptop");
    CHECK(test, dooradd_kit_refused(world, DOORTALK_NOT_ACCEPTED));
    world->sent = newer;
    CHECK_EQ_U64(test, dooradd_kit_finish(world, "Laptop"), DOORTALK_GOOD);
    memcpy(&person, dooradd_kit_event(world, 0, &people_person_added_entry)->payload, sizeof person);
    CHECK_EQ_U64(test, person.person, 2);
}

static void a_code_brings_in_the_last_address_that_began(ctest_t *test) {
    static passkeysim_answer older;
    static passkeysim_answer newer;
    dooradd_kit_world *world = coded();
    people_person_added person;
    (void)dooradd_kit_begin_code(world, dooradd_kit_ada, first_signs);
    (void)dooradd_kit_make(world, 0, PASSKEYSIM_NO_FAULT);
    older = world->sent;
    dooradd_kit_random(world, 64);
    CHECK_EQ_U64(test, dooradd_kit_begin_code(world, dooradd_kit_cyd, first_signs), DOORTALK_GOOD);
    (void)dooradd_kit_make(world, 1, PASSKEYSIM_NO_FAULT);
    newer = world->sent;
    world->sent = older;
    (void)dooradd_kit_finish(world, "Laptop");
    CHECK(test, dooradd_kit_refused(world, DOORTALK_NOT_ACCEPTED));
    world->sent = newer;
    CHECK_EQ_U64(test, dooradd_kit_finish(world, "Laptop"), DOORTALK_GOOD);
    memcpy(&person, dooradd_kit_event(world, 0, &people_person_added_entry)->payload, sizeof person);
    CHECK(test, dooradd_kit_digest(person.address_digest, "9f555025e87bfad98aadd9709ce6a6c3cc61116daf2423fbf0c3c759b22909e6"));
}

static void once_an_owner_has_a_passkey_there_is_no_code(ctest_t *test) {
    static passkeysim_answer second;
    dooradd_kit_world *world = coded();
    (void)dooradd_kit_begin_code(world, dooradd_kit_ada, first_signs);
    (void)dooradd_kit_make(world, 1, PASSKEYSIM_NO_FAULT);
    second = world->sent;
    dooradd_kit_random(world, 64);
    CHECK_EQ_U64(test, come(world, dooradd_kit_ada, 0), DOORTALK_GOOD);
    CHECK_EQ_U64(test, dooradd_kit_code(world, NULL), DOORADD_HAS_AN_OWNER);
    CHECK_EQ_STR(test, world->signs, "");
    world->sent = second;
    CHECK_EQ_U64(test, dooradd_kit_finish(world, "Laptop"), DOORTALK_NOT_ACCEPTED);
    world = owned();
    CHECK_EQ_U64(test, dooradd_kit_code(world, NULL), DOORADD_HAS_AN_OWNER);
    memset(&world->memory.given, 0, sizeof world->memory.given);
    CHECK_EQ_U64(test, dooradd_kit_code(world, NULL), DOORADD_HAS_AN_OWNER);
    CHECK_EQ_STR(test, world->signs, "");
    CHECK_EQ_U64(test, dooradd_kit_begin_code(world, dooradd_kit_cyd, "22222222"), DOORTALK_NOT_ACCEPTED);
}

static void a_code_ends_when_an_owner_can_sign_in(ctest_t *test) {
    dooradd_kit_world *world = coded();
    CHECK_EQ_U64(test, dooradd_kit_begin_code(world, dooradd_kit_ada, first_signs), DOORTALK_GOOD);
    (void)dooradd_kit_make(world, 0, PASSKEYSIM_NO_FAULT);
    world->members.rows[0] = (people_person){.person = 9, .owner = 1};
    world->members.count = 1;
    world->keys.rows[0].person = 9;
    world->keys.count = 1;
    CHECK_EQ_U64(test, dooradd_kit_finish(world, "Laptop"), DOORTALK_NOT_ACCEPTED);
    CHECK(test, !world->memory.code.alive);
}

static dooradd_kit_world *without_passkeys(uint8_t owner) {
    dooradd_kit_world *world = owned();
    world->keys.count = 0;
    world->members.rows[0].owner = owner;
    memset(&world->memory.given, 0, sizeof world->memory.given);
    (void)dooradd_kit_code(world, NULL);
    return world;
}

static void a_code_while_an_owner_has_no_passkey(ctest_t *test) {
    dooradd_kit_world *world = without_passkeys(1);
    CHECK_EQ_U64(test, dooradd_kit_begin_code(world, dooradd_kit_cyd, world->signs), DOORTALK_NOT_ACCEPTED);
    CHECK_EQ_U64(test, world->memory.code.wrong, 1);
    CHECK_EQ_U64(test, come(world, dooradd_kit_ada, 1), DOORTALK_GOOD);
    CHECK_EQ_U64(test, world->memory.result.event_count, 2);
    dooradd_kit_fold(world);
    world = without_passkeys(0);
    CHECK_EQ_U64(test, come(world, dooradd_kit_ada, 1), DOORTALK_GOOD);
    CHECK_EQ_U64(test, world->memory.result.event_count, 3);
    (void)dooradd_kit_event(world, 0, &people_owner_accepted_entry);
    dooradd_kit_fold(world);
    CHECK(test, world->members.count == 1u && world->members.rows[0].owner == 1u);
}

static void removed_checked(ctest_t *test, const dooradd_kit_world *world, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        passkeys_removed removed;
        memcpy(&removed, dooradd_kit_event(world, index, &passkeys_removed_entry)->payload, sizeof removed);
        CHECK(test, removed.key == index + 1u && removed.person == 1u && removed.by_person == 1u);
        CHECK_EQ_U64(test, removed.why, PASSKEYS_REMOVED_BY_RESCUE);
    }
}

static void rescued(ctest_t *test, uint32_t passkeys) {
    dooradd_kit_world *world = owned();
    passkeys_added added;
    for (uint32_t index = 1; index < passkeys; index++) {
        dooradd_kit_second(world, index % 2u);
    }
    world->keys.rows[passkeys] = (passkeys_key){.key = 77, .person = 5};
    world->keys.count++;
    CHECK_EQ_U64(test, dooradd_kit_code(world, dooradd_kit_ada), DOORADD_CODE_MADE);
    CHECK_EQ_U64(test, dooradd_kit_begin_code(world, dooradd_kit_ada, world->signs), DOORTALK_GOOD);
    CHECK(test, answer_has(world, "\"id\":\"AAAAAQ\"") && answer_has(world, "\"exclude\":[]"));
    (void)dooradd_kit_make(world, 3, PASSKEYSIM_NO_FAULT);
    CHECK_EQ_U64(test, dooradd_kit_finish(world, "Laptop"), DOORTALK_GOOD);
    CHECK_EQ_U64(test, world->memory.result.event_count, passkeys + 2u);
    removed_checked(test, world, passkeys);
    memcpy(&added, dooradd_kit_event(world, passkeys, &passkeys_added_entry)->payload, sizeof added);
    CHECK(test, added.key == passkeys + 1u && added.person == 1u && added.how == PASSKEYS_BY_RESCUE);
    (void)dooradd_kit_event(world, passkeys + 1u, &passkeys_session_opened_entry);
    dooradd_kit_fold(world);
    CHECK_EQ_U64(test, world->keys.count, 2);
    CHECK_EQ_U64(test, dooradd_kit_begin_code(world, dooradd_kit_ada, world->signs), DOORTALK_NOT_ACCEPTED);
}

static void a_rescue_ends_the_old_passkeys(ctest_t *test) {
    rescued(test, 2);
    rescued(test, PASSKEYS_KEYS_PER_PERSON);
}

static void a_rescue_code_fits_no_other_address(ctest_t *test) {
    dooradd_kit_world *world = owned();
    people_person *cyd = &world->members.rows[1];
    CHECK_EQ_U64(test, dooradd_kit_code(world, dooradd_kit_cyd), DOORADD_NO_SUCH_OWNER);
    CHECK_EQ_U64(test, dooradd_kit_code(world, dooradd_kit_ben), DOORADD_NO_SUCH_OWNER);
    *cyd = (people_person){.person = 2, .digest_key = 7};
    memcpy(cyd->address_digest, world->owners.rows[1].address_digest, sizeof cyd->address_digest);
    world->members.count = 2;
    CHECK_EQ_U64(test, dooradd_kit_code(world, dooradd_kit_cyd), DOORADD_NO_SUCH_OWNER);
    CHECK_EQ_STR(test, world->signs, "");
    cyd->owner = 1;
    CHECK_EQ_U64(test, dooradd_kit_code(world, dooradd_kit_ada), DOORADD_CODE_MADE);
    CHECK_EQ_U64(test, dooradd_kit_begin_code(world, dooradd_kit_cyd, world->signs), DOORTALK_NOT_ACCEPTED);
    CHECK_EQ_U64(test, world->memory.code.wrong, 1);
    CHECK_EQ_U64(test, dooradd_kit_begin_code(world, dooradd_kit_ada, world->signs), DOORTALK_GOOD);
}

static void a_rescue_is_for_an_owner_who_is_one_still(ctest_t *test) {
    dooradd_kit_world *world = owned();
    (void)dooradd_kit_code(world, dooradd_kit_ada);
    CHECK_EQ_U64(test, dooradd_kit_begin_code(world, dooradd_kit_ada, world->signs), DOORTALK_GOOD);
    (void)dooradd_kit_make(world, 1, PASSKEYSIM_NO_FAULT);
    world->members.rows[0].owner = 0;
    (void)dooradd_kit_finish(world, "Laptop");
    CHECK(test, dooradd_kit_refused(world, DOORTALK_NOT_ACCEPTED));
    world->members.count = 0;
    (void)dooradd_kit_begin_code(world, dooradd_kit_ada, world->signs);
    CHECK(test, dooradd_kit_refused(world, DOORTALK_NOT_ACCEPTED));
}

static void a_rescue_needs_an_address_that_is_still_listed(ctest_t *test) {
    dooradd_kit_world *world = owned();
    world->owners.rows[0] = world->owners.rows[1];
    world->owners.count = 1;
    CHECK_EQ_U64(test, dooradd_kit_code(world, dooradd_kit_ada), DOORADD_NO_SUCH_OWNER);
    CHECK_EQ_STR(test, world->signs, "");
}

static void a_code_needs_time_and_random(ctest_t *test) {
    dooradd_kit_world *world = dooradd_kit_fresh();
    dooradd_wish wish = {.now_us = dooradd_kit_now};
    CHECK_EQ_U64(test, dooradd_code_make(&world->setup, &wish, &world->memory, world->signs), DOORADD_NOT_NOW);
    world->request.now_us = -1;
    CHECK_EQ_U64(test, dooradd_kit_code(world, NULL), DOORADD_NOT_NOW);
    CHECK_EQ_STR(test, world->signs, "");
    world->request.now_us = INT64_MAX - 1;
    CHECK_EQ_U64(test, dooradd_kit_code(world, NULL), DOORADD_CODE_MADE);
    CHECK_EQ_I64(test, world->memory.code.until_us, INT64_MAX);
    world->request.now_us = dooradd_kit_now;
    CHECK_EQ_U64(test, dooradd_kit_code(world, NULL), DOORADD_CODE_MADE);
}

CTEST_SUITE("dooradd_code",
    {"the_signs_of_a_code", the_signs_of_a_code},
    {"a_mail_address_alone_opens_nothing", a_mail_address_alone_opens_nothing},
    {"other_bodies_open_nothing", other_bodies_open_nothing},
    {"the_begin_of_the_first_owner", the_begin_of_the_first_owner},
    {"the_first_owner_comes_in", the_first_owner_comes_in},
    {"five_wrong_codes_and_the_right_one_no_longer_works", five_wrong_codes_and_the_right_one_no_longer_works},
    {"five_wrong_codes_end_a_begin_that_is_open", five_wrong_codes_end_a_begin_that_is_open},
    {"an_address_that_is_not_listed", an_address_that_is_not_listed},
    {"without_the_key_of_the_digests_no_try_is_counted", without_the_key_of_the_digests_no_try_is_counted},
    {"a_code_lives_ten_minutes", a_code_lives_ten_minutes},
    {"a_new_code_ends_the_old_one", a_new_code_ends_the_old_one},
    {"a_code_brings_in_the_last_address_that_began", a_code_brings_in_the_last_address_that_began},
    {"once_an_owner_has_a_passkey_there_is_no_code", once_an_owner_has_a_passkey_there_is_no_code},
    {"a_code_ends_when_an_owner_can_sign_in", a_code_ends_when_an_owner_can_sign_in},
    {"a_code_while_an_owner_has_no_passkey", a_code_while_an_owner_has_no_passkey},
    {"a_rescue_ends_the_old_passkeys", a_rescue_ends_the_old_passkeys},
    {"a_rescue_code_fits_no_other_address", a_rescue_code_fits_no_other_address},
    {"a_rescue_is_for_an_owner_who_is_one_still", a_rescue_is_for_an_owner_who_is_one_still},
    {"a_rescue_needs_an_address_that_is_still_listed", a_rescue_needs_an_address_that_is_still_listed},
    {"a_code_needs_time_and_random", a_code_needs_time_and_random})
