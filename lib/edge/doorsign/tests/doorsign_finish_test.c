#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/edge/doorsign/tests/doorsign_kit.h"

enum { SYNCED = DOORSIGN_KIT_PHONE_SYNCED, SINGLE = DOORSIGN_KIT_PHONE_SINGLE };

static const char random_signs[] = "AAECAwQFBgcICQoLDA0ODxAREhMUFRYXGBkaGxwdHh8";

static passkeys_refused sign_in_refused(uint32_t key, uint8_t reason) {
    return (passkeys_refused){.key = key, .reason = reason, .purpose = PASSKEYS_FOR_SIGN_IN};
}

static doorsign_kit_world *asked(size_t phone) {
    doorsign_kit_world *world = doorsign_kit_fresh();
    doorsign_kit_ask(world, doorsign_kit_sign_in, phone);
    return world;
}

static uint32_t session_of(const doorsign_kit_world *world) {
    passkeys_session_opened opened;
    memcpy(&opened, doorsign_kit_event(world, 1, &passkeys_session_opened_entry)->payload, sizeof opened);
    return opened.session;
}

static bool finished_with(doorsign_kit_world *world, passkeys_used wanted) {
    uint16_t status = doorsign_kit_finish(world);
    const doortalk_event *event = doorsign_kit_event(world, 0, &passkeys_used_entry);
    passkeys_used used;
    memcpy(&used, event->payload, sizeof used);
    world->keys.rows[1].counter = used.counter;
    wanted.counter = used.counter;
    wanted.flags = used.flags;
    return status == DOORTALK_GOOD && doorsign_kit_answered(world, "{}") && world->memory.result.event_count == 2u &&
           event->bytes == sizeof used && memcmp(&used, &wanted, sizeof used) == 0;
}

static void a_sign_in_and_an_act_from_begin_to_end(ctest_t *test) {
    static const passkeys_session_opened session = {
        .until_us = INT64_C(1769817600000000), .session = 41, .person = 3, .key = 12, .kind = 1,
        .token_digest = {0x63, 0x0d, 0xcd, 0x29, 0x66, 0xc4, 0x33, 0x66, 0x91, 0x12, 0x54, 0x48, 0xbb, 0xb2, 0x5b, 0x4f,
                         0xf4, 0x12, 0xa4, 0x9c, 0x73, 0x2d, 0xb2, 0xc8, 0xab, 0xc1, 0xb8, 0x58, 0x1b, 0xd7, 0x10, 0xdd}};
    doorsign_kit_world *world = asked(SINGLE);
    const doortalk_result *result = &world->memory.result;
    CHECK(test, finished_with(world, (passkeys_used){.key = 12, .person = 3, .purpose = PASSKEYS_FOR_SIGN_IN}));
    CHECK_EQ_U64(test, world->keys.rows[1].counter, 2);
    CHECK_EQ_MEM(test, doorsign_kit_event(world, 1, &passkeys_session_opened_entry)->payload, sizeof session, &session,
                 sizeof session);
    CHECK_EQ_STR(test, result->token, random_signs);
    CHECK_EQ_U64(test, result->act, 0);
    world->request.person = DOORSIGN_KIT_ADA;
    doorsign_kit_ask(world, doorsign_kit_act, SINGLE);
    CHECK(test, finished_with(world, (passkeys_used){.act = 900, .key = 12, .person = 3, .purpose = PASSKEYS_FOR_ACT}));
    (void)doorsign_kit_event(world, 1, &acts_agreed_entry);
    CHECK_EQ_STR(test, result->token, "");
    CHECK_EQ_U64(test, result->act, 900);
}

static void each_fault_of_the_pretend_phone_is_refused(ctest_t *test) {
    static const uint8_t reasons[PASSKEYSIM_FAULTS] = {
        [PASSKEYSIM_OTHER_ORIGIN] = PASSKEYS_BAD_ORIGIN,       [PASSKEYSIM_OTHER_ADDRESS] = PASSKEYS_BAD_ADDRESS,
        [PASSKEYSIM_NOT_VERIFIED] = PASSKEYS_NOT_VERIFIED,     [PASSKEYSIM_COUNTER_STILL] = PASSKEYS_BAD_COUNTER,
        [PASSKEYSIM_WRONG_BACKUP] = PASSKEYS_BAD_BACKUP,       [PASSKEYSIM_SIGNATURE_BIT] = PASSKEYS_BAD_SIGNATURE,
        [PASSKEYSIM_OLD_CHALLENGE] = PASSKEYS_BAD_CHALLENGE,   [PASSKEYSIM_FOREIGN_FRAME] = PASSKEYS_BAD_FRAME};
    for (passkeysim_fault fault = PASSKEYSIM_OTHER_ORIGIN; fault < PASSKEYSIM_NO_ANSWER; fault++) {
        doorsign_kit_world *world = doorsign_kit_fresh();
        CHECK_EQ_U64(test, doorsign_kit_begin(world, doorsign_kit_sign_in), DOORTALK_GOOD);
        CHECK_EQ_I64(test, doorsign_kit_touch(world, SINGLE, fault), PASSKEYSIM_OK);
        (void)doorsign_kit_finish(world);
        CHECK(test, doorsign_kit_refused(world, sign_in_refused(DOORSIGN_KIT_KEY_SINGLE, reasons[fault])));
        CHECK_EQ_I64(test, doorsign_kit_begin(world, doorsign_kit_sign_in), DOORTALK_GOOD);
        CHECK_EQ_I64(test, doorsign_kit_touch(world, SINGLE, PASSKEYSIM_NO_ANSWER), PASSKEYSIM_SILENT);
    }
}

static void a_challenge_works_once(ctest_t *test) {
    doorsign_kit_world *world = asked(SYNCED);
    CHECK_EQ_U64(test, doorsign_kit_finish(world), DOORTALK_GOOD);
    (void)doorsign_kit_finish(world);
    CHECK(test, doorsign_kit_refused(world, sign_in_refused(DOORSIGN_KIT_KEY_SYNCED, PASSKEYS_BAD_CHALLENGE)));
    world = asked(SYNCED);
    world->sent.signature[world->sent.signature_size - 1] ^= 1u;
    (void)doorsign_kit_finish(world);
    CHECK(test, doorsign_kit_refused(world, sign_in_refused(DOORSIGN_KIT_KEY_SYNCED, PASSKEYS_BAD_SIGNATURE)));
    world->sent.signature[world->sent.signature_size - 1] ^= 1u;
    (void)doorsign_kit_finish(world);
    CHECK(test, doorsign_kit_refused(world, sign_in_refused(DOORSIGN_KIT_KEY_SYNCED, PASSKEYS_BAD_CHALLENGE)));
}

static void a_challenge_is_over_after_five_minutes(ctest_t *test) {
    doorsign_kit_world *world = asked(SYNCED);
    world->request.now_us = doorsign_kit_now + 299999999;
    CHECK_EQ_U64(test, doorsign_kit_finish(world), DOORTALK_GOOD);
    world = asked(SYNCED);
    world->request.now_us = doorsign_kit_now + 300000000;
    (void)doorsign_kit_finish(world);
    CHECK(test, doorsign_kit_refused(world, sign_in_refused(DOORSIGN_KIT_KEY_SYNCED, PASSKEYS_BAD_CHALLENGE)));
}

static void another_browser_cannot_finish(ctest_t *test) {
    static const uint8_t other[DOORTALK_RANDOM_BYTES] = {0x78};
    const uint8_t *const browsers[] = {other, NULL};
    for (size_t index = 0; index < 2; index++) {
        doorsign_kit_world *world = asked(SYNCED);
        world->request.browser = browsers[index];
        (void)doorsign_kit_finish(world);
        CHECK(test, doorsign_kit_refused(world, sign_in_refused(DOORSIGN_KIT_KEY_SYNCED, PASSKEYS_BAD_CHALLENGE)));
        world->request.browser = world->browser;
        CHECK_EQ_U64(test, doorsign_kit_finish(world), DOORTALK_GOOD);
    }
}

static void an_unknown_passkey(ctest_t *test) {
    doorsign_kit_world *world = asked(SYNCED);
    world->keys.rows[0] = world->keys.rows[1];
    (void)doorsign_kit_finish(world);
    CHECK(test, doorsign_kit_refused(world, sign_in_refused(0, PASSKEYS_BAD_KEY)));
}

static void the_user_must_be_the_person(ctest_t *test) {
    static const char *const others[] = {"AAAABA", "AAAA"};
    doorsign_kit_world *world = asked(SYNCED);
    world->user = "AAAAAw";
    CHECK_EQ_U64(test, doorsign_kit_finish(world), DOORTALK_GOOD);
    for (size_t index = 0; index < 2; index++) {
        world = asked(SYNCED);
        world->user = others[index];
        (void)doorsign_kit_finish(world);
        CHECK(test, doorsign_kit_refused(world, sign_in_refused(DOORSIGN_KIT_KEY_SYNCED, PASSKEYS_BAD_PERSON)));
    }
}

static void who_was_taken_out_gets_no_session(ctest_t *test) {
    doorsign_kit_world *world = asked(SYNCED);
    world->members.rows[0] = world->members.rows[1];
    (void)doorsign_kit_finish(world);
    CHECK(test, doorsign_kit_refused(world, sign_in_refused(DOORSIGN_KIT_KEY_SYNCED, PASSKEYS_BAD_PERSON)));
}

static void two_sessions_before_the_state_moves(ctest_t *test) {
    static const uint32_t wanted[] = {41, 42, 61};
    doorsign_kit_world *world = doorsign_kit_fresh();
    for (size_t index = 0; index < 3; index++) {
        world->sessions.last = index == 2 ? 60 : DOORSIGN_KIT_LAST_SESSION;
        doorsign_kit_ask(world, doorsign_kit_sign_in, SYNCED);
        CHECK_EQ_U64(test, doorsign_kit_finish(world), DOORTALK_GOOD);
        CHECK_EQ_U64(test, session_of(world), wanted[index]);
    }
}

static void no_place_for_a_session(ctest_t *test) {
    doorsign_kit_world *world = asked(SYNCED);
    world->sessions.count = PASSKEYS_SESSIONS_MOST;
    for (uint32_t index = 0; index < PASSKEYS_SESSIONS_MOST; index++) {
        world->sessions.rows[index].person = 9;
    }
    CHECK_EQ_U64(test, doorsign_kit_finish(world), DOORTALK_NOT_NOW);
    CHECK(test, world->memory.result.event_count == 0u && world->memory.result.token[0] == '\0');
    world->sessions.rows[7].person = DOORSIGN_KIT_ADA;
    doorsign_kit_ask(world, doorsign_kit_sign_in, SYNCED);
    CHECK_EQ_U64(test, doorsign_kit_finish(world), DOORTALK_GOOD);
    world->sessions.last = UINT32_MAX;
    doorsign_kit_ask(world, doorsign_kit_sign_in, SYNCED);
    CHECK_EQ_U64(test, doorsign_kit_finish(world), DOORTALK_NOT_NOW);
    CHECK_EQ_U64(test, world->memory.result.event_count, 0);
}

typedef struct body_change {
    const char *from;
    const char *until;
    const char *put;
    uint32_t key;
} body_change;

static uint16_t sent_with(doorsign_kit_world *world, const body_change *change) {
    static char before[DOORSIGN_KIT_BODY_ROOM];
    core_buf_t out;
    const char *start;
    doorsign_kit_write_body(world);
    memcpy(before, world->body, sizeof before);
    start = strstr(before, change->from);
    (void)core_buf_init(&out, world->body, sizeof world->body);
    core_buf_put(&out, before, (size_t)(start - before));
    core_buf_put_str(&out, core_str_from_cstr(change->put));
    core_buf_put_str(&out, core_str_from_cstr(strstr(start, change->until)));
    core_buf_put(&out, "", 1);
    return doorsign_kit_send(world);
}

static void bodies_that_cannot_be_read(ctest_t *test) {
    static const char signs_of_73[] = "\"signature\":\"AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA"
                                      "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA";
    static const body_change changes[] = {{",\"user\"", "}", "", 0},
                                          {"}", "}", ",\"more\":\"\"", 0},
                                          {"{\"id\":\"", "\",\"clientData", "{\"id\":\"", 0},
                                          {"\"signature\":\"", "\",\"user", signs_of_73, 0},
                                          {"\"user\":\"\"", "}", "\"user\":\"AAAAAAA\"", 0},
                                          {"\"clientData\":\"", "\",\"authData", "\"clientData\":\"e30", 11}};
    for (size_t index = 0; index < sizeof changes / sizeof changes[0]; index++) {
        doorsign_kit_world *world = asked(SYNCED);
        (void)sent_with(world, &changes[index]);
        CHECK(test, doorsign_kit_refused(world, sign_in_refused(changes[index].key, PASSKEYS_BAD_DATA)));
        CHECK_EQ_U64(test, doorsign_kit_finish(world), DOORTALK_GOOD);
    }
}

CTEST_SUITE("doorsign_finish",
    {"a_sign_in_and_an_act_from_begin_to_end", a_sign_in_and_an_act_from_begin_to_end},
    {"each_fault_of_the_pretend_phone_is_refused", each_fault_of_the_pretend_phone_is_refused},
    {"a_challenge_works_once", a_challenge_works_once},
    {"a_challenge_is_over_after_five_minutes", a_challenge_is_over_after_five_minutes},
    {"another_browser_cannot_finish", another_browser_cannot_finish}, {"an_unknown_passkey", an_unknown_passkey},
    {"the_user_must_be_the_person", the_user_must_be_the_person},
    {"who_was_taken_out_gets_no_session", who_was_taken_out_gets_no_session},
    {"two_sessions_before_the_state_moves", two_sessions_before_the_state_moves},
    {"no_place_for_a_session", no_place_for_a_session}, {"bodies_that_cannot_be_read", bodies_that_cannot_be_read})
