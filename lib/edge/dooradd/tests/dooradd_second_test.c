#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/edge/dooradd/tests/dooradd_kit.h"
#include "lib/mod/acts/catalog/acts_rules.h"

static const int64_t minute_us = 60000000;
static const char second[] = "{\"way\":\"second\"}";
static const char with_act[] = "{\"way\":\"second\",\"act\":500}";
static const char question[] = "Add one more passkey for person 1. Whoever has this passkey can sign in as this person.";

static dooradd_kit_world *signed_in(void) {
    dooradd_kit_world *world = dooradd_kit_fresh();
    dooradd_kit_random(world, 200);
    dooradd_kit_first_owner(world);
    dooradd_kit_random(world, 0);
    world->request.person = 1;
    return world;
}

static dooradd_kit_world *agreed(void) {
    dooradd_kit_world *world = signed_in();
    dooradd_kit_ask_second(world);
    (void)dooradd_kit_yes(world);
    return world;
}

static dooradd_kit_world *begun(void) {
    dooradd_kit_world *world = agreed();
    (void)dooradd_kit_begin(world, with_act);
    (void)dooradd_kit_make(world, 1, PASSKEYSIM_NO_FAULT);
    return world;
}

static void ben_comes_in(ctest_t *test, dooradd_kit_world *world) {
    dooradd_kit_random(world, 40);
    CHECK_EQ_U64(test, dooradd_kit_invite(world, 1, "{\"address\":\"ben@example.org\",\"name\":\"Ben B.\"}"), DOORTALK_GOOD);
    dooradd_kit_fold(world);
    dooradd_kit_random(world, 80);
    CHECK_EQ_U64(test, dooradd_kit_begin_link(world), DOORTALK_GOOD);
    (void)dooradd_kit_make(world, 2, PASSKEYSIM_NO_FAULT);
}

static bool gone(dooradd_kit_world *world, const char *body) {
    (void)dooradd_kit_begin(world, body);
    return dooradd_kit_refused(world, DOORTALK_GONE) && world->memory.table.count == 0u;
}

static void a_question_first(ctest_t *test) {
    dooradd_kit_world *world = signed_in();
    const doortalk_event *event;
    acts_asked wanted = {.until_us = INT64_C(1767226200000000), .reference = UINT64_C(283686952306183), .asker = 1,
                         .whose = 1, .kind = ACTS_NEW_PASSKEY, .text_bytes = 87, .asker_class = ACTS_ASKER_PERSON,
                         .asking_part = ACTS_PART_PEOPLE};
    CHECK_EQ_U64(test, dooradd_kit_begin(world, second), DOORTALK_GOOD);
    CHECK(test, dooradd_kit_answered(world, "{}") && world->memory.result.event_count == 1u);
    event = dooradd_kit_event(world, 0, &acts_asked_entry);
    dooradd_kit_bytes("5b70bc659da4382271bc1f19326d3372b742e6d461c0f77fcb1b7541801a28ad", wanted.subject_digest);
    CHECK_EQ_MEM(test, event->payload, sizeof wanted, &wanted, sizeof wanted);
    CHECK_EQ_MEM(test, event->payload + sizeof wanted, event->bytes - sizeof wanted, question, strlen(question));
    CHECK(test, world->memory.table.count == 0u);
}

static void an_open_question_is_told_again(ctest_t *test) {
    dooradd_kit_world *world = signed_in();
    CHECK_EQ_U64(test, dooradd_kit_begin(world, second), DOORTALK_GOOD);
    dooradd_kit_fold(world);
    CHECK(test, dooradd_kit_answered(world, "{\"act\":\"500\"}"));
    CHECK_EQ_U64(test, dooradd_kit_begin(world, second), DOORTALK_GOOD);
    CHECK(test, dooradd_kit_answered(world, "{\"act\":\"500\"}") && world->memory.result.event_count == 0u);
}

static void a_new_question_when_the_old_one_is_no_longer_open(ctest_t *test) {
    dooradd_kit_world *world = agreed();
    CHECK_EQ_U64(test, dooradd_kit_begin(world, second), DOORTALK_GOOD);
    CHECK_EQ_U64(test, world->memory.result.event_count, 1);
    world = agreed();
    world->acts.rows[0].person = 0;
    world->request.now_us = world->acts.rows[0].until_us;
    (void)dooradd_kit_begin(world, second);
    CHECK_EQ_U64(test, world->memory.result.event_count, 1);
}

static void a_new_passkey_without_a_touch_of_the_old_one_is_refused(ctest_t *test) {
    dooradd_kit_world *world = agreed();
    acts_open *row = &world->acts.rows[0];
    static acts_open good;
    good = *row;
    CHECK(test, gone(world, "{\"way\":\"second\",\"act\":501}"));
    row->person = 0;
    CHECK(test, gone(world, with_act));
    row->person = 2;
    CHECK(test, gone(world, with_act));
    *row = good;
    row->until_us = world->request.now_us;
    CHECK(test, gone(world, with_act));
    row->until_us = good.until_us + 1;
    CHECK(test, gone(world, with_act));
    *row = good;
    CHECK_EQ_U64(test, dooradd_kit_begin(world, with_act), DOORTALK_GOOD);
    CHECK_EQ_U64(test, dooradd_kit_begin(world, "{\"way\":\"second\",\"act\":0}"), DOORTALK_NOT_ACCEPTED);
}

static void a_yes_to_another_question_adds_nothing(ctest_t *test) {
    enum { CASES = 6 };
    for (size_t index = 0; index < CASES; index++) {
        dooradd_kit_world *world = agreed();
        acts_open *row = &world->acts.rows[0];
        row->whose = index == 0 ? 2u : row->whose;
        row->kind = index == 1 ? ACTS_KEY : row->kind;
        row->asking_part = index == 2 ? ACTS_PART_KEYS : row->asking_part;
        row->asker = index == 3 ? 2u : row->asker;
        row->asker_class = index == 4 ? ACTS_ASKER_AGENT : row->asker_class;
        row->subject_digest[0] ^= index == 5 ? 1u : 0u;
        CHECK(test, gone(world, with_act));
    }
}

static void the_begin_after_the_yes(ctest_t *test) {
    const doortalk_result *result = &begun()->memory.result;
    core_str_t answer = {result->answer, result->answer_bytes};
    core_str_t name = core_str_from_cstr("\"user\":{\"id\":\"AAAAAQ\",\"name\":\"ada@example.org\"},\"exclude\":[\"");
    CHECK_EQ_U64(test, core_str_find(answer, name) + name.len + DOORTALK_TOKEN_SIGNS + 3, answer.len);
}

static void a_named_person_sees_the_name(ctest_t *test) {
    const core_str_t user = core_str_from_cstr("\"user\":{\"id\":\"AAAAAg\",\"name\":\"Ben B.\"},\"exclude\":[\"");
    dooradd_kit_world *world = signed_in();
    const doortalk_result *result = &world->memory.result;
    ben_comes_in(test, world);
    CHECK_EQ_U64(test, dooradd_kit_finish(world, "Phone"), DOORTALK_GOOD);
    dooradd_kit_fold(world);
    world->request.person = 2;
    dooradd_kit_random(world, 130);
    CHECK_EQ_U64(test, dooradd_kit_begin(world, second), DOORTALK_GOOD);
    dooradd_kit_fold(world);
    (void)dooradd_kit_yes(world);
    CHECK_EQ_U64(test, dooradd_kit_begin(world, with_act), DOORTALK_GOOD);
    CHECK(test, core_str_find((core_str_t){result->answer, result->answer_bytes}, user) != CORE_NPOS);
    world->members.rows[1].name[0] ^= 1;
    (void)dooradd_kit_begin(world, with_act);
    CHECK(test, dooradd_kit_refused(world, DOORTALK_NOT_NOW));
}

static void after_the_yes_it_is_added(ctest_t *test) {
    dooradd_kit_world *world = begun();
    const doortalk_result *result = &world->memory.result;
    passkeys_added added;
    acts_ended wanted = {.act = 500, .reference = world->acts.rows[0].reference, .by_person = 1, .how = ACTS_DONE,
                         .asking_part = ACTS_PART_PEOPLE};
    CHECK_EQ_U64(test, dooradd_kit_finish(world, "Phone"), DOORTALK_GOOD);
    CHECK(test, result->event_count == 2u && result->token[0] == '\0' && dooradd_kit_answered(world, "{}"));
    memcpy(&added, dooradd_kit_event(world, 0, &passkeys_added_entry)->payload, sizeof added);
    CHECK(test, added.key == 2u && added.person == 1u && added.how == PASSKEYS_BY_TOUCH && added.act == 500u);
    CHECK_EQ_MEM(test, dooradd_kit_event(world, 1, &acts_ended_entry)->payload, sizeof wanted, &wanted, sizeof wanted);
}

static void one_yes_adds_one_passkey(ctest_t *test) {
    static passkeysim_answer first;
    dooradd_kit_world *world = begun();
    first = world->sent;
    dooradd_kit_random(world, 90);
    CHECK_EQ_U64(test, dooradd_kit_begin(world, with_act), DOORTALK_GOOD);
    (void)dooradd_kit_make(world, 2, PASSKEYSIM_NO_FAULT);
    CHECK_EQ_U64(test, dooradd_kit_finish(world, "Phone"), DOORTALK_GOOD);
    world->sent = first;
    (void)dooradd_kit_finish(world, "Phone");
    CHECK(test, dooradd_kit_refused(world, DOORTALK_NOT_ACCEPTED));
    CHECK(test, gone(world, with_act));
}

static void a_used_yes_stays_used_after_an_invitation(ctest_t *test) {
    static passkeysim_answer from_ben;
    dooradd_kit_world *world = agreed();
    ben_comes_in(test, world);
    from_ben = world->sent;
    world->request.person = 1;
    dooradd_kit_random(world, 120);
    CHECK_EQ_U64(test, dooradd_kit_begin(world, with_act), DOORTALK_GOOD);
    (void)dooradd_kit_make(world, 1, PASSKEYSIM_NO_FAULT);
    CHECK_EQ_U64(test, dooradd_kit_finish(world, "Phone"), DOORTALK_GOOD);
    world->sent = from_ben;
    CHECK_EQ_U64(test, dooradd_kit_finish(world, "Phone"), DOORTALK_GOOD);
    CHECK(test, gone(world, with_act));
}

static void what_changed_before_the_finish(ctest_t *test) {
    enum { CASES = 6 };
    for (size_t index = 0; index < CASES; index++) {
        dooradd_kit_world *world = begun();
        world->request.person = index == 0 ? 0u : 1u;
        world->request.person = index == 1 ? 2u : world->request.person;
        world->request.now_us += index == 2 ? 10 * minute_us : 0;
        world->acts.count = index == 3 ? 0u : 1u;
        world->members.count = index == 4 ? 0u : 1u;
        world->acts.rows[0].person = index == 5 ? 0u : 1u;
        (void)dooradd_kit_finish(world, "Phone");
        CHECK(test, dooradd_kit_refused(world, DOORTALK_NOT_ACCEPTED));
    }
}

static void a_yes_ends_after_ten_minutes(ctest_t *test) {
    dooradd_kit_world *world = agreed();
    world->request.now_us += 10 * minute_us - 1;
    CHECK_EQ_U64(test, dooradd_kit_begin(world, with_act), DOORTALK_GOOD);
    (void)dooradd_kit_make(world, 1, PASSKEYSIM_NO_FAULT);
    world->request.now_us++;
    (void)dooradd_kit_finish(world, "Phone");
    CHECK(test, dooradd_kit_refused(world, DOORTALK_NOT_ACCEPTED));
}

static void who_may_not(ctest_t *test) {
    dooradd_kit_world *world = signed_in();
    world->request.person = 0;
    (void)dooradd_kit_begin(world, second);
    CHECK(test, dooradd_kit_refused(world, DOORTALK_NOT_SIGNED_IN));
    world->request.person = 2;
    CHECK_EQ_U64(test, dooradd_kit_begin(world, second), DOORTALK_MAY_NOT);
    CHECK(test, dooradd_kit_answered(world, "{\"text\":\"You have no passkey here.\"}"));
    world->request.person = 1;
    world->keys.count = 0;
    CHECK_EQ_U64(test, dooradd_kit_begin(world, second), DOORTALK_MAY_NOT);
    world->keys.count = PASSKEYS_KEYS_PER_PERSON;
    for (size_t index = 0; index < PASSKEYS_KEYS_PER_PERSON; index++) {
        world->keys.rows[index].person = 1;
    }
    CHECK_EQ_U64(test, dooradd_kit_begin(world, second), DOORTALK_MAY_NOT);
    CHECK(test, dooradd_kit_answered(world, "{\"text\":\"You have eight passkeys. Remove one first.\"}"));
    CHECK(test, world->memory.result.event_count == 0u);
    world->keys.count--;
    CHECK_EQ_U64(test, dooradd_kit_begin(world, second), DOORTALK_GOOD);
}

static void a_ninth_passkey_at_the_finish(ctest_t *test) {
    dooradd_kit_world *world = begun();
    world->keys.count = PASSKEYS_KEYS_PER_PERSON;
    for (size_t index = 0; index < PASSKEYS_KEYS_PER_PERSON; index++) {
        world->keys.rows[index].person = 1;
    }
    (void)dooradd_kit_finish(world, "Phone");
    CHECK(test, dooradd_kit_refused(world, DOORTALK_NOT_ACCEPTED));
}

static void too_many_questions(ctest_t *test) {
    dooradd_kit_world *world = signed_in();
    for (uint32_t index = 0; index < ACTS_FROM_ONE_ASKER_MOST; index++) {
        world->acts.rows[index] = (acts_open){.act = index + 1u, .until_us = INT64_MAX, .asker = 1, .kind = ACTS_KEY,
                                              .asker_class = ACTS_ASKER_PERSON};
    }
    world->acts.count = ACTS_FROM_ONE_ASKER_MOST;
    (void)dooradd_kit_begin(world, second);
    CHECK(test, dooradd_kit_refused(world, DOORTALK_TOO_MANY));
}

CTEST_SUITE("dooradd_second",
    {"a_question_first", a_question_first},
    {"an_open_question_is_told_again", an_open_question_is_told_again},
    {"a_new_question_when_the_old_one_is_no_longer_open", a_new_question_when_the_old_one_is_no_longer_open},
    {"a_new_passkey_without_a_touch_of_the_old_one_is_refused", a_new_passkey_without_a_touch_of_the_old_one_is_refused},
    {"a_yes_to_another_question_adds_nothing", a_yes_to_another_question_adds_nothing},
    {"the_begin_after_the_yes", the_begin_after_the_yes},
    {"a_named_person_sees_the_name", a_named_person_sees_the_name},
    {"after_the_yes_it_is_added", after_the_yes_it_is_added},
    {"one_yes_adds_one_passkey", one_yes_adds_one_passkey},
    {"a_used_yes_stays_used_after_an_invitation", a_used_yes_stays_used_after_an_invitation},
    {"what_changed_before_the_finish", what_changed_before_the_finish},
    {"a_yes_ends_after_ten_minutes", a_yes_ends_after_ten_minutes},
    {"who_may_not", who_may_not},
    {"a_ninth_passkey_at_the_finish", a_ninth_passkey_at_the_finish},
    {"too_many_questions", too_many_questions})
