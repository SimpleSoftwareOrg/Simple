#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/edge/doorsign/tests/doorsign_kit.h"

enum { DIGIT_AT = 32, SHORT_DEVICE = 32, TEXT_BYTES = DOORSIGN_KIT_TEXT_ROOM - 1 };

typedef struct held_proof {
    uint8_t bytes[DOORTALK_PAYLOAD_ROOM];
    uint8_t digest[ACTS_DIGEST_BYTES];
    char text[DOORSIGN_KIT_TEXT_ROOM];
    doorsign_act act;
    doorsign_proof proof;
    es256_key_t key;
} held_proof;

static held_proof held;

static void act_of_the_kit(void) {
    memset(held.digest, 0xAB, sizeof held.digest);
    memcpy(held.text, doorsign_kit_text, sizeof held.text);
    held.act = (doorsign_act){DOORSIGN_KIT_ACT, held.digest, {held.text, sizeof held.text - 1u}, ACTS_KEY};
}

static bool challenge_is(const uint8_t wanted[PASSKEYCHECK_CHALLENGE_BYTES]) {
    uint8_t random[DOORTALK_RANDOM_BYTES];
    uint8_t got[PASSKEYCHECK_CHALLENGE_BYTES] = {0};
    for (uint8_t index = 0; index < sizeof random; index++) {
        random[index] = index;
    }
    return doorsign_challenge(&held.act, random, got) && memcmp(got, wanted, sizeof got) == 0;
}

static void the_challenge_of_an_act(ctest_t *test) {
    static const uint8_t wanted[4][PASSKEYCHECK_CHALLENGE_BYTES] = {
        {0xba, 0xd9, 0x2d, 0xff, 0xaa, 0xf9, 0x46, 0x91, 0x6c, 0xc6, 0x93, 0x1d, 0xcd, 0x87, 0xb0, 0xe2,
         0xa7, 0x0e, 0x99, 0xcc, 0x3e, 0xa7, 0xb7, 0xc0, 0x1a, 0xba, 0xb7, 0x96, 0xbd, 0xdf, 0x4a, 0xae},
        {0x64, 0xf7, 0xc3, 0x67, 0xc0, 0xcc, 0x34, 0xa5, 0x60, 0x2f, 0xda, 0x27, 0x74, 0xf0, 0xea, 0x82,
         0x2e, 0x71, 0xcb, 0x49, 0xb0, 0xa7, 0x48, 0x79, 0x44, 0xf5, 0xa3, 0x3f, 0xf5, 0x6c, 0x62, 0xc6},
        {0xdd, 0xd7, 0xcc, 0x98, 0x17, 0xa5, 0x51, 0xa6, 0x7e, 0x3c, 0xb6, 0xda, 0x78, 0xab, 0x7e, 0x89,
         0xe4, 0x87, 0x36, 0xb9, 0x64, 0x0c, 0x2a, 0x2d, 0x8b, 0x18, 0x76, 0x31, 0x00, 0x04, 0xfa, 0xd8},
        {0x39, 0xdc, 0xe9, 0xad, 0xba, 0x6d, 0xf5, 0x3d, 0xca, 0x22, 0xa5, 0xa3, 0x72, 0xff, 0xf2, 0x9d,
         0xd3, 0x41, 0x73, 0x77, 0x40, 0x75, 0xbf, 0x1a, 0x6e, 0x18, 0x52, 0xd4, 0x01, 0x8c, 0xc5, 0xa9}
    };
    act_of_the_kit();
    CHECK(test, challenge_is(wanted[0]));
    held.text[DIGIT_AT] = '0';
    CHECK_EQ_STR(test, held.text, "Give key 5 to program 2.\nUntil 30 January.");
    CHECK(test, challenge_is(wanted[1]));
    act_of_the_kit();
    held.act.act++;
    CHECK(test, challenge_is(wanted[2]));
    act_of_the_kit();
    held.act.kind++;
    CHECK(test, challenge_is(wanted[3]));
}

static void proof_with(size_t phone, uint16_t text_bytes) {
    doorsign_kit_world *world = doorsign_kit_fresh();
    const uint8_t *place = held.bytes + sizeof(acts_agreed);
    const doortalk_event *event;
    acts_agreed agreed;
    world->request.person = DOORSIGN_KIT_ADA;
    world->acts.rows[0].text_bytes = text_bytes;
    doorsign_kit_ask(world, doorsign_kit_act, phone);
    (void)doorsign_kit_finish(world);
    event = doorsign_kit_event(world, 1, &acts_agreed_entry);
    memcpy(held.bytes, event->payload, event->bytes);
    memcpy(&agreed, held.bytes, sizeof agreed);
    act_of_the_kit();
    held.act.text.len = text_bytes;
    memcpy(held.key.x, world->keys.rows[phone].point_x, sizeof held.key.x);
    memcpy(held.key.y, world->keys.rows[phone].point_y, sizeof held.key.y);
    held.proof = (doorsign_proof){.address = world->setup.address, .origin = world->setup.origin, .random = place};
    place += agreed.random_bytes;
    held.proof.device = (es256_bytes_t){place, agreed.device_bytes};
    place += agreed.device_bytes;
    held.proof.client = (core_str_t){(const char *)place, agreed.client_bytes};
    place += agreed.client_bytes;
    held.proof.signature = (es256_bytes_t){place, agreed.signature_bytes};
}

static void proof_of(size_t phone) { proof_with(phone, TEXT_BYTES); }

static bool holds(void) {
    static passkeycheck_work work;
    return doorsign_proof_ok(&held.act, &held.key, &held.proof, &work);
}

static void a_changed_text_breaks_the_proof(ctest_t *test) {
    for (size_t phone = 0; phone < 2; phone++) {
        proof_of(phone);
        CHECK(test, holds());
        held.text[0] = 'g';
        CHECK(test, !holds());
        act_of_the_kit();
        CHECK(test, holds());
    }
}

static void an_act_without_a_text_has_no_proof(ctest_t *test) {
    proof_with(0, 1);
    CHECK(test, holds());
    proof_with(0, 0);
    CHECK(test, !holds());
}

static void each_other_part_breaks_the_proof(ctest_t *test) {
    static const uint8_t few[SHORT_DEVICE] = {0};
    proof_of(1);
    held.act.act++;
    CHECK(test, !holds());
    act_of_the_kit();
    held.act.kind++;
    CHECK(test, !holds());
    act_of_the_kit();
    held.digest[31] ^= 1u;
    CHECK(test, !holds());
    act_of_the_kit();
    for (size_t place = sizeof(acts_agreed); held.bytes + place < held.proof.signature.bytes + held.proof.signature.size; place += 5) {
        held.bytes[place] ^= 1u;
        CHECK(test, !holds());
        held.bytes[place] ^= 1u;
    }
    CHECK(test, holds());
    held.proof.device = (es256_bytes_t){few, sizeof few};
    CHECK(test, !holds());
}

static void another_place_or_key_breaks_the_proof(ctest_t *test) {
    const doorsign_kit_world *world;
    proof_of(0);
    held.proof.address = core_str_from_cstr("door2.example");
    CHECK(test, !holds());
    proof_of(0);
    held.proof.origin = core_str_from_cstr("https://door.example:8443");
    CHECK(test, !holds());
    proof_of(0);
    world = doorsign_kit_fresh();
    memcpy(held.key.x, world->keys.rows[2].point_x, sizeof held.key.x);
    memcpy(held.key.y, world->keys.rows[2].point_y, sizeof held.key.y);
    CHECK(test, !holds());
}

static void a_sign_in_is_no_proof(ctest_t *test) {
    doorsign_kit_world *world;
    proof_of(0);
    world = doorsign_kit_fresh();
    doorsign_kit_ask(world, doorsign_kit_sign_in, 0);
    held.proof.random = world->memory.table.rows[0].challenge;
    held.proof.device = (es256_bytes_t){world->sent.device, world->sent.device_size};
    held.proof.client = (core_str_t){world->sent.client, world->sent.client_size};
    held.proof.signature = (es256_bytes_t){world->sent.signature, world->sent.signature_size};
    CHECK(test, !holds());
    CHECK_EQ_U64(test, doorsign_kit_finish(world), DOORTALK_GOOD);
}

CTEST_SUITE("doorsign_proof", {"the_challenge_of_an_act", the_challenge_of_an_act},
    {"a_changed_text_breaks_the_proof", a_changed_text_breaks_the_proof},
    {"an_act_without_a_text_has_no_proof", an_act_without_a_text_has_no_proof},
    {"each_other_part_breaks_the_proof", each_other_part_breaks_the_proof},
    {"another_place_or_key_breaks_the_proof", another_place_or_key_breaks_the_proof},
    {"a_sign_in_is_no_proof", a_sign_in_is_no_proof})
