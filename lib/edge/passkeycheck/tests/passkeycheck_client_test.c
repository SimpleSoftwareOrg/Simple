#include <string.h>

#include "ctest/ctest.h"
#include "lib/edge/passkeycheck/tests/passkeycheck_expect.h"

static void both_give(ctest_t *test, const passkeycheck_wish *wish, passkeycheck_code wanted) {
    passkeycheck_wish made = *wish;
    passkeycheck_expect_touch(test, wish, wanted);
    made.type = passkeycheck_kit_good_new.type;
    made.flags = passkeycheck_kit_good_new.flags;
    made.id_size = passkeycheck_kit_good_new.id_size;
    passkeycheck_expect_new(test, &made, wanted);
}

static void t_another_type_is_refused(ctest_t *test) {
    passkeycheck_wish touch = passkeycheck_kit_good_touch;
    passkeycheck_wish made = passkeycheck_kit_good_new;
    touch.type = "webauthn.create";
    made.type = "webauthn.get";
    passkeycheck_expect_touch(test, &touch, PASSKEYCHECK_E_TYPE);
    passkeycheck_expect_new(test, &made, PASSKEYCHECK_E_TYPE);
    touch.type = "webauthn.gets";
    made.type = "webauthn.creat";
    passkeycheck_expect_touch(test, &touch, PASSKEYCHECK_E_TYPE);
    passkeycheck_expect_new(test, &made, PASSKEYCHECK_E_TYPE);
    touch.type = "payment.get";
    passkeycheck_expect_touch(test, &touch, PASSKEYCHECK_E_TYPE);
}

static void t_every_changed_bit_of_the_challenge_is_refused(ctest_t *test) {
    uint8_t *ours = passkeycheck_kit_now.challenge;
    passkeycheck_kit_build(&passkeycheck_kit_good_touch);
    passkeycheck_kit_sign();
    for (size_t bit = 0; bit < PASSKEYCHECK_CHALLENGE_BYTES * 8; bit++) {
        ours[bit / 8] ^= (uint8_t)(1u << bit % 8);
        CHECK_EQ_I64(test, passkeycheck_kit_touch(), PASSKEYCHECK_E_CHALLENGE);
        ours[bit / 8] ^= (uint8_t)(1u << bit % 8);
    }
    CHECK_EQ_I64(test, passkeycheck_kit_touch(), PASSKEYCHECK_OK);
}

static void t_another_challenge_is_refused(ctest_t *test) {
    static const char *const others[] = {"", "AAEC", "AAECAwQFBgcICQoLDA0ODxAREhMUFRYXGBkaGxwdHg",
                                         "AAECAwQFBgcICQoLDA0ODxAREhMUFRYXGBkaGxwdHh8A",
                                         "AAECAwQFBgcICQoLDA0ODxAREhMUFRYXGBkaGxwdHh4"};
    passkeycheck_wish wish = passkeycheck_kit_good_touch;
    for (size_t index = 0; index < sizeof others / sizeof others[0]; index++) {
        wish.challenge = others[index];
        both_give(test, &wish, PASSKEYCHECK_E_CHALLENGE);
    }
}

static void t_a_shorter_challenge_does_not_stand_for_zeros(ctest_t *test) {
    passkeycheck_wish wish = passkeycheck_kit_good_touch;
    wish.challenge = "AAAA";
    passkeycheck_kit_build(&wish);
    passkeycheck_kit_sign();
    memset(passkeycheck_kit_now.challenge, 0, sizeof passkeycheck_kit_now.challenge);
    CHECK_EQ_I64(test, passkeycheck_kit_touch(), PASSKEYCHECK_E_CHALLENGE);
}

static void origins_are_refused(ctest_t *test, const char *const *others, size_t count) {
    passkeycheck_wish wish = passkeycheck_kit_good_touch;
    for (size_t index = 0; index < count; index++) {
        wish.origin = others[index];
        both_give(test, &wish, PASSKEYCHECK_E_ORIGIN);
    }
}

static void t_another_port_is_another_origin(ctest_t *test) {
    static const char *const others[] = {"https://door.example:8443", "https://door.example:443"};
    origins_are_refused(test, others, 2);
}

static void t_an_origin_that_only_begins_like_ours_is_refused(ctest_t *test) {
    static const char *const others[] = {"https://door.example.other.example", "https://door.example/",
                                         "https://door.exampl"};
    origins_are_refused(test, others, 3);
}

static void t_another_origin_is_refused(ctest_t *test) {
    static const char *const others[] = {"", "http://door.example", "https://Door.example", "https://a.door.example",
                                         "door.example"};
    origins_are_refused(test, others, 5);
}

static void t_a_use_inside_a_foreign_frame_is_refused(ctest_t *test) {
    static const char *const frames[] = {",\"crossOrigin\":true",
                                         ",\"crossOrigin\":false,\"topOrigin\":\"https://frame.example\"",
                                         ",\"topOrigin\":\"https://door.example\"", ",\"topOrigin\":\"\""};
    passkeycheck_wish wish = passkeycheck_kit_good_touch;
    for (size_t index = 0; index < sizeof frames / sizeof frames[0]; index++) {
        wish.behind = frames[index];
        both_give(test, &wish, PASSKEYCHECK_E_FRAME);
    }
    wish.behind = "";
    both_give(test, &wish, PASSKEYCHECK_OK);
}

static void t_client_data_that_cannot_be_read_is_refused(ctest_t *test) {
    static const char *const ends[] = {",\"type\":\"webauthn.get\"", ",\"crossOrigin\":1", ",", "}"};
    passkeycheck_wish wish = passkeycheck_kit_good_touch;
    for (size_t index = 0; index < sizeof ends / sizeof ends[0]; index++) {
        wish.behind = ends[index];
        both_give(test, &wish, PASSKEYCHECK_E_CLIENT);
    }
}

CTEST_SUITE("passkeycheck_client", {"another_type_is_refused", t_another_type_is_refused},
            {"every_changed_bit_of_the_challenge_is_refused", t_every_changed_bit_of_the_challenge_is_refused},
            {"another_challenge_is_refused", t_another_challenge_is_refused},
            {"a_shorter_challenge_does_not_stand_for_zeros", t_a_shorter_challenge_does_not_stand_for_zeros},
            {"another_port_is_another_origin", t_another_port_is_another_origin},
            {"an_origin_that_only_begins_like_ours_is_refused", t_an_origin_that_only_begins_like_ours_is_refused},
            {"another_origin_is_refused", t_another_origin_is_refused},
            {"a_use_inside_a_foreign_frame_is_refused", t_a_use_inside_a_foreign_frame_is_refused},
            {"client_data_that_cannot_be_read_is_refused", t_client_data_that_cannot_be_read_is_refused})
