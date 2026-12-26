#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/edge/dooradd/tests/dooradd_kit.h"

enum { MINUTE_US = 60000000, PHONE = 1 };

static const int64_t week_us = INT64_C(604800000000);
static const char ben[] = "{\"address\":\"ben@example.org\",\"name\":\"Ben B.\"}";
static const char eve[] = "{\"address\":\"eve@example.org\"}";
static char ben_link[DOORTALK_TOKEN_SIGNS + 1];
static char eve_link[DOORTALK_TOKEN_SIGNS + 1];

static void invited(dooradd_kit_world *world, const char *body, uint8_t random, char link[DOORTALK_TOKEN_SIGNS + 1]) {
    dooradd_kit_random(world, random);
    (void)dooradd_kit_invite(world, 1, body);
    memcpy(link, world->memory.result.answer + world->memory.result.answer_bytes - 2 - DOORTALK_TOKEN_SIGNS, DOORTALK_TOKEN_SIGNS);
    dooradd_kit_fold(world);
}

static dooradd_kit_world *ready(void) {
    dooradd_kit_world *world = dooradd_kit_fresh();
    dooradd_kit_first_owner(world);
    invited(world, ben, 40, ben_link);
    dooradd_kit_random(world, 80);
    return world;
}

static uint16_t begin(dooradd_kit_world *world, const char *link) {
    static char body[128];
    core_buf_t out;
    (void)core_buf_init(&out, body, sizeof body);
    core_buf_put_str(&out, core_str_from_cstr("{\"way\":\"invite\",\"code\":\""));
    core_buf_put_str(&out, core_str_from_cstr(link));
    core_buf_put_str(&out, core_str_from_cstr("\"}"));
    return dooradd_kit_begin(world, core_buf_cstr(&out));
}

static dooradd_kit_world *begun(void) {
    dooradd_kit_world *world = ready();
    (void)begin(world, ben_link);
    (void)dooradd_kit_make(world, PHONE, PASSKEYSIM_NO_FAULT);
    return world;
}

static bool opens(uint8_t text_sort, const uint8_t *sealed, const char *wanted) {
    dooradd_kit_world *world = dooradd_kit_same();
    uint8_t bytes[64];
    size_t size = strlen(wanted);
    core_str_t text = {(const char *)sealed, size + PERSONSEAL_ADDED_BYTES};
    personseal_label label = {.key_number = 2, .key_sort = PERSONSEAL_OF_PERSON, .key_version = 1, .text_sort = text_sort};
    personseal_room room = {.bytes = bytes, .capacity = sizeof bytes};
    return world->setup.seals.open(world->setup.seals.context, &label, text, &room) && room.length == size &&
           memcmp(bytes, wanted, size) == 0;
}

static void an_invited_person_begins(ctest_t *test) {
    dooradd_kit_world *world = begun();
    CHECK(test, dooradd_kit_answered(world, "{\"challenge\":\"UFFSU1RVVldYWVpbXF1eX2BhYmNkZWZnaGlqa2xtbm8\",\"rpId\":"
                                            "\"door.example\",\"user\":{\"id\":\"AAAAAg\",\"name\":\"Ben B.\"},\"exclude\":[]}"));
}

static void person_checked(ctest_t *test, const dooradd_kit_world *world) {
    const uint8_t *payload = dooradd_kit_event(world, 0, &people_person_added_entry)->payload;
    people_person_added wanted = {.person = 2, .by_person = 1, .invite = 1, .address_bytes = 43, .name_bytes = 34,
                                  .digest_key = DOORADD_KIT_DIGEST_KEY, .held = PEOPLE_SEALED, .seal_version = 1,
                                  .key_sort = PEOPLE_KEY_OF_PERSON};
    dooradd_kit_bytes("237cf538266be38fedd3192ad9662edd149d25ada36f6c5da5509629728ae498", wanted.address_digest);
    CHECK_EQ_MEM(test, payload, sizeof wanted, &wanted, sizeof wanted);
    CHECK(test, opens(PERSONSEAL_ADDRESS, payload + sizeof wanted, "ben@example.org"));
    CHECK(test, opens(PERSONSEAL_NAME, payload + sizeof wanted + wanted.address_bytes, "Ben B."));
}

static void an_invited_person_comes_in(ctest_t *test) {
    dooradd_kit_world *world = begun();
    const uint8_t *payload;
    passkeys_added added;
    CHECK_EQ_U64(test, dooradd_kit_finish(world, "Laptop"), DOORTALK_GOOD);
    CHECK_EQ_U64(test, world->memory.result.event_count, 3);
    person_checked(test, world);
    payload = dooradd_kit_event(world, 1, &passkeys_added_entry)->payload;
    memcpy(&added, payload, sizeof added);
    CHECK(test, added.key == 2u && added.person == 2u && added.how == PASSKEYS_BY_INVITE && added.act == 0u);
    CHECK(test, opens(PERSONSEAL_PASSKEY_NAME, payload + sizeof added + added.id_bytes, "Laptop"));
    (void)dooradd_kit_event(world, 2, &passkeys_session_opened_entry);
    dooradd_kit_fold(world);
    CHECK(test, world->members.count == 2u && world->members.rows[1].owner == 0u && world->invites.count == 0u);
}

static void a_listed_address_comes_as_a_member(ctest_t *test) {
    dooradd_kit_world *world = ready();
    char link[DOORTALK_TOKEN_SIGNS + 1] = {0};
    invited(world, "{\"address\":\"cyd@example.org\"}", 120, link);
    CHECK_EQ_U64(test, begin(world, link), DOORTALK_GOOD);
    (void)dooradd_kit_make(world, PHONE, PASSKEYSIM_NO_FAULT);
    CHECK_EQ_U64(test, dooradd_kit_finish(world, "Laptop"), DOORTALK_GOOD);
    CHECK_EQ_U64(test, world->memory.result.event_count, 3);
    dooradd_kit_fold(world);
    CHECK(test, world->members.count == 2u && world->members.rows[1].owner == 0u);
}

static void an_invitation_used_twice_gives_one_person(ctest_t *test) {
    static passkeysim_answer other;
    dooradd_kit_world *world = begun();
    other = world->sent;
    world->browser[0] = 1;
    dooradd_kit_random(world, 81);
    CHECK_EQ_U64(test, begin(world, ben_link), DOORTALK_GOOD);
    (void)dooradd_kit_make(world, 2, PASSKEYSIM_NO_FAULT);
    CHECK_EQ_U64(test, dooradd_kit_finish(world, "Laptop"), DOORTALK_GOOD);
    world->sent = other;
    world->browser[0] = 0x77;
    (void)dooradd_kit_finish(world, "Laptop");
    CHECK(test, dooradd_kit_refused(world, DOORTALK_NOT_ACCEPTED));
    (void)begin(world, ben_link);
    CHECK(test, dooradd_kit_refused(world, DOORTALK_NOT_ACCEPTED));
}

static void a_used_invitation_stays_used(ctest_t *test) {
    static passkeysim_answer other;
    dooradd_kit_world *world = begun();
    other = world->sent;
    dooradd_kit_random(world, 81);
    (void)begin(world, ben_link);
    (void)dooradd_kit_make(world, 2, PASSKEYSIM_NO_FAULT);
    CHECK_EQ_U64(test, dooradd_kit_finish(world, "Laptop"), DOORTALK_GOOD);
    dooradd_kit_fold(world);
    world->sent = other;
    (void)dooradd_kit_finish(world, "Laptop");
    CHECK(test, dooradd_kit_refused(world, DOORTALK_NOT_ACCEPTED));
    (void)begin(world, ben_link);
    CHECK(test, dooradd_kit_refused(world, DOORTALK_NOT_ACCEPTED));
    CHECK_EQ_U64(test, world->members.count, 2);
}

static void comes_in(ctest_t *test, const char *link, uint8_t random, size_t phone) {
    dooradd_kit_world *world = dooradd_kit_same();
    dooradd_kit_random(world, random);
    CHECK_EQ_U64(test, begin(world, link), DOORTALK_GOOD);
    (void)dooradd_kit_make(world, phone, PASSKEYSIM_NO_FAULT);
    CHECK_EQ_U64(test, dooradd_kit_finish(world, "Laptop"), DOORTALK_GOOD);
}

static void a_used_invitation_stays_used_after_the_next_one(ctest_t *test) {
    dooradd_kit_world *world = ready();
    invited(world, eve, 120, eve_link);
    comes_in(test, ben_link, 80, PHONE);
    comes_in(test, eve_link, 81, 2);
    dooradd_kit_random(world, 82);
    (void)begin(world, ben_link);
    CHECK(test, dooradd_kit_refused(world, DOORTALK_NOT_ACCEPTED));
    (void)begin(world, eve_link);
    CHECK(test, dooradd_kit_refused(world, DOORTALK_NOT_ACCEPTED));
}

static void two_people_at_the_same_time(ctest_t *test) {
    static passkeysim_answer first;
    for (int fold = 0; fold < 2; fold++) {
        dooradd_kit_world *world = ready();
        invited(world, eve, 120, eve_link);
        dooradd_kit_random(world, 80);
        CHECK_EQ_U64(test, begin(world, ben_link), DOORTALK_GOOD);
        (void)dooradd_kit_make(world, PHONE, PASSKEYSIM_NO_FAULT);
        first = world->sent;
        dooradd_kit_random(world, 81);
        CHECK_EQ_U64(test, begin(world, eve_link), DOORTALK_GOOD);
        (void)dooradd_kit_make(world, 2, PASSKEYSIM_NO_FAULT);
        CHECK_EQ_U64(test, dooradd_kit_finish(world, "Laptop"), DOORTALK_GOOD);
        if (fold == 1) {
            dooradd_kit_fold(world);
        }
        world->sent = first;
        (void)dooradd_kit_finish(world, "Laptop");
        CHECK(test, dooradd_kit_refused(world, DOORTALK_CHANGED));
        CHECK_EQ_U64(test, begin(world, ben_link), DOORTALK_GOOD);
        (void)dooradd_kit_make(world, PHONE, PASSKEYSIM_NO_FAULT);
        CHECK_EQ_U64(test, dooradd_kit_finish(world, "Laptop"), DOORTALK_GOOD);
    }
}

static uint16_t begun_at(int64_t later_us) {
    dooradd_kit_world *world = ready();
    world->request.now_us = dooradd_kit_now + later_us;
    return begin(world, ben_link);
}

static void an_invitation_ends_after_seven_days(ctest_t *test) {
    dooradd_kit_world *world = ready();
    CHECK_EQ_U64(test, begun_at(week_us - 1), DOORTALK_GOOD);
    CHECK_EQ_U64(test, begun_at(week_us), DOORTALK_NOT_ACCEPTED);
    world = ready();
    world->request.now_us = dooradd_kit_now + week_us;
    world->seal_fails = true;
    CHECK_EQ_U64(test, begin(world, ben_link), DOORTALK_NOT_ACCEPTED);
    world = ready();
    world->request.now_us = dooradd_kit_now + week_us - 1;
    CHECK_EQ_U64(test, begin(world, ben_link), DOORTALK_GOOD);
    (void)dooradd_kit_make(world, PHONE, PASSKEYSIM_NO_FAULT);
    world->request.now_us++;
    (void)dooradd_kit_finish(world, "Laptop");
    CHECK(test, dooradd_kit_refused(world, DOORTALK_NOT_ACCEPTED));
}

static void readdressed(dooradd_kit_world *world) {
    const core_str_t address = {"eve@example.org", 15};
    people_invite *row = &world->invites.rows[0];
    personseal_label label = {.key_number = 1, .key_sort = PERSONSEAL_OF_INVITATION, .text_sort = PERSONSEAL_ADDRESS};
    personseal_room room = {.bytes = (uint8_t *)row->address, .capacity = sizeof row->address};
    dooradd_marks marks = {0};
    (void)world->setup.seals.seal(world->setup.seals.context, &label, address, &room);
    (void)world->setup.seals.marks(world->setup.seals.context, address, &marks);
    memcpy(row->address_digest, marks.rows[0].digest, sizeof row->address_digest);
}

static void an_invitation_that_was_withdrawn_or_changed(ctest_t *test) {
    dooradd_kit_world *world = begun();
    world->invites.count = 0;
    CHECK_EQ_U64(test, dooradd_kit_finish(world, "Laptop"), DOORTALK_NOT_ACCEPTED);
    world = begun();
    readdressed(world);
    CHECK_EQ_U64(test, dooradd_kit_finish(world, "Laptop"), DOORTALK_NOT_ACCEPTED);
    CHECK_EQ_U64(test, begin(world, ben_link), DOORTALK_GOOD);
    world = begun();
    world->invites.rows[0].address_digest[0] ^= 1u;
    CHECK_EQ_U64(test, dooradd_kit_finish(world, "Laptop"), DOORTALK_NOT_ACCEPTED);
    world = ready();
    world->invites.rows[0].held = PEOPLE_PLAIN;
    CHECK_EQ_U64(test, begin(world, ben_link), DOORTALK_NOT_NOW);
}

static void a_changed_link_opens_nothing(ctest_t *test) {
    dooradd_kit_world *world = ready();
    ben_link[0] ^= 1;
    CHECK_EQ_U64(test, begin(world, ben_link), DOORTALK_NOT_ACCEPTED);
    ben_link[0] ^= 1;
    ben_link[DOORTALK_TOKEN_SIGNS - 1] = '\0';
    CHECK_EQ_U64(test, begin(world, ben_link), DOORTALK_NOT_ACCEPTED);
    CHECK_EQ_U64(test, begin(world, ""), DOORTALK_NOT_ACCEPTED);
    CHECK_EQ_U64(test, world->memory.table.count, 0);
}

static void somebody_who_came_in_by_now(ctest_t *test) {
    for (int early = 0; early < 2; early++) {
        dooradd_kit_world *world = early == 1 ? ready() : begun();
        people_person *row = &world->members.rows[1];
        *row = (people_person){.person = 9, .digest_key = 7};
        memcpy(row->address_digest, world->invites.rows[0].address_digest, sizeof row->address_digest);
        world->members.count = 2;
        (void)(early == 1 ? begin(world, ben_link) : dooradd_kit_finish(world, "Laptop"));
        CHECK(test, dooradd_kit_refused(world, DOORTALK_NOT_ACCEPTED));
    }
}

static void refused(ctest_t *test, dooradd_kit_world *world) {
    (void)dooradd_kit_finish(world, "Laptop");
    CHECK(test, dooradd_kit_refused(world, DOORTALK_NOT_ACCEPTED));
}

static void a_challenge_works_once(ctest_t *test) {
    dooradd_kit_world *world = begun();
    world->browser[0] ^= 1u;
    refused(test, world);
    world->browser[0] ^= 1u;
    world->request.now_us += (int64_t)DOORTALK_MINUTES * MINUTE_US;
    refused(test, world);
    world = begun();
    world->sent.id[0] ^= 1u;
    refused(test, world);
    world->sent.id[0] ^= 1u;
    refused(test, world);
    world = begun();
    CHECK_EQ_U64(test, dooradd_kit_finish(world, "Laptop"), DOORTALK_GOOD);
    refused(test, world);
}

static void a_phone_with_a_fault(ctest_t *test) {
    static const passkeysim_fault faults[] = {PASSKEYSIM_OTHER_ORIGIN, PASSKEYSIM_OTHER_ADDRESS, PASSKEYSIM_NOT_VERIFIED,
                                              PASSKEYSIM_WRONG_BACKUP, PASSKEYSIM_FOREIGN_FRAME};
    for (size_t index = 0; index < sizeof faults / sizeof faults[0]; index++) {
        dooradd_kit_world *world = ready();
        CHECK_EQ_U64(test, begin(world, ben_link), DOORTALK_GOOD);
        CHECK_EQ_U64(test, dooradd_kit_make(world, PHONE, faults[index]), PASSKEYSIM_OK);
        refused(test, world);
        CHECK_EQ_U64(test, begin(world, ben_link), DOORTALK_GOOD);
    }
}

static void a_fault_uses_nothing_up(ctest_t *test) {
    dooradd_kit_world *world = dooradd_kit_fresh();
    for (int fails = 1; fails >= 0; fails--) {
        if (fails == 1) {
            (void)dooradd_kit_code(world, NULL);
        }
        CHECK_EQ_U64(test, dooradd_kit_begin_code(world, dooradd_kit_ada, world->signs), DOORTALK_GOOD);
        (void)dooradd_kit_make(world, PHONE, PASSKEYSIM_NO_FAULT);
        world->seal_fails = fails == 1;
        CHECK_EQ_U64(test, dooradd_kit_finish(world, "Laptop"), fails == 1 ? DOORTALK_NOT_NOW : DOORTALK_GOOD);
        CHECK_EQ_U64(test, world->memory.result.event_count, fails == 1 ? 0 : 4);
    }
}

static void a_key_that_changes_between_two_texts(ctest_t *test) {
    dooradd_kit_world *world = begun();
    world->version_moves = true;
    (void)dooradd_kit_finish(world, "Laptop");
    CHECK(test, dooradd_kit_refused(world, DOORTALK_NOT_NOW));
}

static void a_name_of_the_device(ctest_t *test) {
    static const char longest[] = "nnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnn";
    dooradd_kit_world *world = begun();
    passkeys_added added;
    CHECK_EQ_U64(test, dooradd_kit_finish(world, ""), DOORTALK_NOT_ACCEPTED);
    CHECK_EQ_U64(test, dooradd_kit_finish(world, longest), DOORTALK_NOT_ACCEPTED);
    CHECK_EQ_U64(test, dooradd_kit_finish(world, longest + 1), DOORTALK_GOOD);
    memcpy(&added, dooradd_kit_event(world, 1, &passkeys_added_entry)->payload, sizeof added);
    CHECK_EQ_U64(test, added.name_bytes, PASSKEYS_NAME_MOST + PERSONSEAL_ADDED_BYTES);
}

static void no_place_for_a_person(ctest_t *test) {
    dooradd_kit_world *world = ready();
    world->members.count = PEOPLE_MOST;
    (void)begin(world, ben_link);
    CHECK(test, dooradd_kit_refused(world, DOORTALK_NOT_NOW));
    world->members.count = 1;
    world->members.last = UINT32_MAX;
    (void)begin(world, ben_link);
    CHECK(test, dooradd_kit_refused(world, DOORTALK_NOT_NOW));
    world->members.last = 1;
    CHECK_EQ_U64(test, begin(world, ben_link), DOORTALK_GOOD);
    world = begun();
    world->members.last = 2;
    (void)dooradd_kit_finish(world, "Laptop");
    CHECK(test, dooradd_kit_refused(world, DOORTALK_CHANGED));
}

static void ben_is_here_under_the_older_key(dooradd_kit_world *world) {
    people_person *row = &world->members.rows[1];
    dooradd_marks marks = {0};
    world->two_digests = true;
    (void)world->setup.seals.marks(world, core_str_from_cstr(dooradd_kit_ben), &marks);
    *row = (people_person){.person = 9, .digest_key = marks.rows[0].number};
    memcpy(row->address_digest, marks.rows[0].digest, sizeof row->address_digest);
    world->members.count = 2;
}

static void somebody_known_by_an_older_digest(ctest_t *test) {
    dooradd_kit_world *world = begun();
    ben_is_here_under_the_older_key(world);
    CHECK(test, world->members.rows[1].digest_key == DOORADD_KIT_OLDER_KEY);
    (void)dooradd_kit_finish(world, "Laptop");
    CHECK(test, dooradd_kit_refused(world, DOORTALK_NOT_ACCEPTED));
    (void)begin(world, ben_link);
    CHECK(test, dooradd_kit_refused(world, DOORTALK_NOT_ACCEPTED));
    (void)dooradd_kit_invite(world, 1, ben);
    CHECK(test, dooradd_kit_refused(world, DOORTALK_CHANGED));
    (void)dooradd_kit_invite(world, 1, "{\"address\":\"ada@example.org\"}");
    CHECK(test, dooradd_kit_refused(world, DOORTALK_CHANGED));
    world->members.count = 1;
    CHECK_EQ_U64(test, begin(world, ben_link), DOORTALK_GOOD);
}

static void no_place_for_a_passkey(ctest_t *test) {
    dooradd_kit_world *world = begun();
    world->keys.last = UINT32_MAX;
    (void)dooradd_kit_finish(world, "Laptop");
    CHECK(test, dooradd_kit_refused(world, DOORTALK_NOT_NOW));
    world = begun();
    world->keys.count = PASSKEYS_KEYS_MOST;
    (void)dooradd_kit_finish(world, "Laptop");
    CHECK(test, dooradd_kit_refused(world, DOORTALK_NOT_NOW));
    world = begun();
    world->sessions.count = PASSKEYS_SESSIONS_MOST;
    (void)dooradd_kit_finish(world, "Laptop");
    CHECK(test, dooradd_kit_refused(world, DOORTALK_NOT_NOW));
    world = begun();
    memcpy(world->keys.rows[0].key_id, world->sent.id, sizeof world->sent.id);
    refused(test, world);
}

static void sixty_four_are_open_at_most(ctest_t *test) {
    dooradd_kit_world *world = ready();
    for (uint8_t index = 0; index < DOORTALK_OPEN_MOST; index++) {
        world->browser[0] = index;
        CHECK_EQ_U64(test, begin(world, ben_link), DOORTALK_GOOD);
    }
    world->browser[0] = DOORTALK_OPEN_MOST;
    (void)begin(world, ben_link);
    CHECK(test, dooradd_kit_refused(world, DOORTALK_TOO_MANY));
}

CTEST_SUITE("dooradd_join",
    {"an_invited_person_begins", an_invited_person_begins},
    {"an_invited_person_comes_in", an_invited_person_comes_in},
    {"a_listed_address_comes_as_a_member", a_listed_address_comes_as_a_member},
    {"an_invitation_used_twice_gives_one_person", an_invitation_used_twice_gives_one_person},
    {"a_used_invitation_stays_used", a_used_invitation_stays_used},
    {"a_used_invitation_stays_used_after_the_next_one", a_used_invitation_stays_used_after_the_next_one},
    {"two_people_at_the_same_time", two_people_at_the_same_time},
    {"an_invitation_ends_after_seven_days", an_invitation_ends_after_seven_days},
    {"an_invitation_that_was_withdrawn_or_changed", an_invitation_that_was_withdrawn_or_changed},
    {"a_changed_link_opens_nothing", a_changed_link_opens_nothing},
    {"somebody_who_came_in_by_now", somebody_who_came_in_by_now},
    {"a_challenge_works_once", a_challenge_works_once},
    {"a_phone_with_a_fault", a_phone_with_a_fault},
    {"a_fault_uses_nothing_up", a_fault_uses_nothing_up},
    {"a_key_that_changes_between_two_texts", a_key_that_changes_between_two_texts},
    {"a_name_of_the_device", a_name_of_the_device},
    {"no_place_for_a_person", no_place_for_a_person},
    {"somebody_known_by_an_older_digest", somebody_known_by_an_older_digest},
    {"no_place_for_a_passkey", no_place_for_a_passkey},
    {"sixty_four_are_open_at_most", sixty_four_are_open_at_most})
