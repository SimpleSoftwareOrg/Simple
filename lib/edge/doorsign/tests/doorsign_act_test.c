#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/edge/doorsign/tests/doorsign_kit.h"
#include "lib/rt/evcat/evcat.h"

enum { SYNCED = DOORSIGN_KIT_PHONE_SYNCED, OTHER_ACT = 901 };

static doorsign_kit_world *signed_in(void) {
    doorsign_kit_world *world = doorsign_kit_fresh();
    world->request.person = DOORSIGN_KIT_ADA;
    return world;
}

static doorsign_kit_world *asked(size_t phone) {
    doorsign_kit_world *world = signed_in();
    doorsign_kit_ask(world, doorsign_kit_act, phone);
    return world;
}

static bool refused(doorsign_kit_world *world, uint32_t key, uint8_t reason) {
    (void)doorsign_kit_finish(world);
    return world->memory.result.act == 0u &&
           doorsign_kit_refused(world, (passkeys_refused){.key = key, .reason = reason, .purpose = PASSKEYS_FOR_ACT});
}

static void a_touch_of_another_person_does_not_agree(ctest_t *test) {
    static const uint32_t others[] = {DOORSIGN_KIT_BEN, 0};
    CHECK(test, refused(asked(DOORSIGN_KIT_PHONE_BEN), DOORSIGN_KIT_KEY_BEN, PASSKEYS_BAD_PERSON));
    for (size_t index = 0; index < 2; index++) {
        doorsign_kit_world *world = asked(SYNCED);
        world->request.person = others[index];
        CHECK(test, refused(world, DOORSIGN_KIT_KEY_SYNCED, PASSKEYS_BAD_PERSON));
    }
}

static void the_yes_carries_the_reference_of_its_act(ctest_t *test) {
    doorsign_kit_world *world = signed_in();
    const passkeysim_answer *sent = &world->sent;
    const doortalk_event *event;
    static uint8_t wanted[DOORTALK_PAYLOAD_ROOM];
    acts_agreed agreed = {.act = 900, .reference = UINT64_MAX, .person = 3, .key = 11, .random_bytes = 32, .asking_part = 5};
    size_t place = sizeof agreed + ACTS_RANDOM_BYTES;
    world->acts.rows[0].reference = UINT64_MAX;
    world->acts.rows[0].asking_part = ACTS_PART_APPLICATION;
    doorsign_kit_ask(world, doorsign_kit_act, SYNCED);
    CHECK_EQ_U64(test, doorsign_kit_finish(world), DOORTALK_GOOD);
    event = doorsign_kit_event(world, 1, &acts_agreed_entry);
    agreed.device_bytes = sent->device_size & UINT16_MAX;
    agreed.client_bytes = sent->client_size & UINT16_MAX;
    agreed.signature_bytes = sent->signature_size & UINT16_MAX;
    memcpy(wanted, &agreed, sizeof agreed);
    memset(wanted + sizeof agreed, 0x5A, ACTS_RANDOM_BYTES);
    memcpy(wanted + place, sent->device, sent->device_size);
    place += sent->device_size;
    memcpy(wanted + place, sent->client, sent->client_size);
    place += sent->client_size;
    memcpy(wanted + place, sent->signature, sent->signature_size);
    place += sent->signature_size;
    CHECK_EQ_MEM(test, event->payload, event->bytes, wanted, place);
    CHECK(test, evcat_layout(event->entry, event->payload, place & UINT16_MAX) == EVCAT_VALID);
    CHECK(test, evcat_values(event->entry, event->payload, place & UINT16_MAX) == EVCAT_VALID);
}

static void an_act_that_changed_after_the_begin(ctest_t *test) {
    enum { GONE_CASES = 3 };
    doorsign_kit_world *world = asked(SYNCED);
    world->acts.rows[0].text[0] = 'g';
    CHECK(test, refused(world, DOORSIGN_KIT_KEY_SYNCED, PASSKEYS_BAD_CHALLENGE));
    for (size_t index = 0; index < GONE_CASES; index++) {
        world = asked(SYNCED);
        world->acts.rows[0].person = index == 0 ? DOORSIGN_KIT_BEN : 0u;
        world->acts.rows[0].until_us = index == 1 ? doorsign_kit_now : INT64_MAX;
        world->acts.count = index == 2 ? 0u : 1u;
        CHECK_EQ_U64(test, doorsign_kit_finish(world), DOORTALK_GONE);
        CHECK(test, doorsign_kit_answered(world, "{}") && world->memory.result.event_count == 0u);
        CHECK(test, world->memory.result.act == 0u && world->memory.table.count == 0u);
    }
}

static void a_touch_for_one_act_is_not_good_for_another(ctest_t *test) {
    doorsign_kit_world *world = signed_in();
    acts_agreed agreed;
    world->acts.rows[1] = world->acts.rows[0];
    world->acts.rows[1].act = OTHER_ACT;
    world->acts.count = 2;
    doorsign_kit_ask(world, doorsign_kit_act, SYNCED);
    CHECK_EQ_U64(test, doorsign_kit_begin(world, "{\"for\":\"act\",\"act\":901}"), DOORTALK_GOOD);
    CHECK_EQ_U64(test, doorsign_kit_finish(world), DOORTALK_GOOD);
    memcpy(&agreed, doorsign_kit_event(world, 1, &acts_agreed_entry)->payload, sizeof agreed);
    CHECK_EQ_U64(test, agreed.act, DOORSIGN_KIT_ACT);
    CHECK_EQ_U64(test, world->memory.table.count, 1);
    (void)doorsign_kit_finish(world);
    CHECK_EQ_U64(test, world->memory.result.status, DOORTALK_NOT_ACCEPTED);
    CHECK_EQ_U64(test, world->memory.table.count, 1);
}

static void a_sign_in_never_agrees(ctest_t *test) {
    doorsign_kit_world *world = asked(SYNCED);
    const doortalk_result *result = &world->memory.result;
    doorsign_kit_ask(world, doorsign_kit_sign_in, SYNCED);
    CHECK_EQ_U64(test, doorsign_kit_finish(world), DOORTALK_GOOD);
    CHECK(test, result->event_count == 2u && result->events[1].entry == &passkeys_session_opened_entry);
    CHECK(test, result->act == 0u && world->memory.table.count == 1u);
}

static void what_not_counted_means(ctest_t *test) {
    static const uint16_t wanted[] = {503, 403, 404, 404, 404, 409, 503, 503};
    doorsign_kit_world *world = asked(SYNCED);
    for (uint8_t why = 0; why < sizeof wanted / sizeof wanted[0]; why++) {
        CHECK_EQ_U64(test, doorsign_kit_finish(world), why == 0 ? DOORTALK_GOOD : DOORTALK_NOT_ACCEPTED);
        doorsign_not_counted(why, &world->memory.result);
        CHECK_EQ_U64(test, world->memory.result.status, wanted[why]);
        CHECK(test, doorsign_kit_answered(world, why == 1 ? "{\"text\":\"Your touch does not count here.\"}" : "{}"));
        CHECK(test, world->memory.result.event_count == 0u && world->memory.result.act == 0u);
    }
}

CTEST_SUITE("doorsign_act",
    {"a_touch_of_another_person_does_not_agree", a_touch_of_another_person_does_not_agree},
    {"the_yes_carries_the_reference_of_its_act", the_yes_carries_the_reference_of_its_act},
    {"an_act_that_changed_after_the_begin", an_act_that_changed_after_the_begin},
    {"a_touch_for_one_act_is_not_good_for_another", a_touch_for_one_act_is_not_good_for_another},
    {"a_sign_in_never_agrees", a_sign_in_never_agrees}, {"what_not_counted_means", what_not_counted_means})
