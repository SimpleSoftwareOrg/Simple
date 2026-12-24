#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/passkeydata/passkeydata.h"

#define TYPE "\"type\":\"webauthn.get\""
#define CHALLENGE "\"challenge\":\"AAEC\""
#define ORIGIN "\"origin\":\"https://door.example\""
#define NEEDED TYPE "," CHALLENGE "," ORIGIN

static passkeydata_client client;

static passkeydata_code read(const char *text) {
    static char scratch[PASSKEYDATA_SCRATCH_BYTES];
    return passkeydata_client_read(core_str_from_cstr(text), scratch, sizeof scratch, &client);
}

static void t_a_challenge_given_twice_is_refused(ctest_t *t) {
    CHECK_EQ_I64(t, read("{" NEEDED "}"), PASSKEYDATA_OK);
    CHECK_EQ_I64(t, read("{" NEEDED "," CHALLENGE "}"), PASSKEYDATA_E_TWICE);
    CHECK_EQ_I64(t, read("{" NEEDED ",\"challenge\":\"AAED\"}"), PASSKEYDATA_E_TWICE);
    CHECK_EQ_I64(t, read("{" NEEDED ",\"ch\\u0061llenge\":\"AAED\"}"), PASSKEYDATA_E_TWICE);
    CHECK(t, client.challenge.ptr == NULL);
}

static void t_every_other_key_given_twice_is_refused(ctest_t *t) {
    CHECK_EQ_I64(t, read("{" NEEDED "," TYPE "}"), PASSKEYDATA_E_TWICE);
    CHECK_EQ_I64(t, read("{" NEEDED "," ORIGIN "}"), PASSKEYDATA_E_TWICE);
    CHECK_EQ_I64(t, read("{" NEEDED ",\"crossOrigin\":true,\"crossOrigin\":false}"), PASSKEYDATA_E_TWICE);
    CHECK_EQ_I64(t, read("{" NEEDED ",\"topOrigin\":\"a\",\"topOrigin\":\"a\"}"), PASSKEYDATA_E_TWICE);
}

static void t_each_of_the_first_three_is_needed(ctest_t *t) {
    CHECK_EQ_I64(t, read("{" CHALLENGE "," ORIGIN "}"), PASSKEYDATA_E_MISSING);
    CHECK_EQ_I64(t, read("{" TYPE "," ORIGIN "}"), PASSKEYDATA_E_MISSING);
    CHECK_EQ_I64(t, read("{" TYPE "," CHALLENGE "}"), PASSKEYDATA_E_MISSING);
    CHECK_EQ_I64(t, read("{}"), PASSKEYDATA_E_MISSING);
    CHECK_EQ_I64(t, read("{\"inner\":{" NEEDED "}}"), PASSKEYDATA_E_MISSING);
}

static void t_a_value_of_a_wrong_type_is_refused(ctest_t *t) {
    CHECK_EQ_I64(t, read("{\"type\":1," CHALLENGE "," ORIGIN "}"), PASSKEYDATA_E_VALUE);
    CHECK_EQ_I64(t, read("{" TYPE ",\"challenge\":[\"AAEC\"]," ORIGIN "}"), PASSKEYDATA_E_VALUE);
    CHECK_EQ_I64(t, read("{" TYPE "," CHALLENGE ",\"origin\":{}}"), PASSKEYDATA_E_VALUE);
    CHECK_EQ_I64(t, read("{" NEEDED ",\"crossOrigin\":\"true\"}"), PASSKEYDATA_E_VALUE);
    CHECK_EQ_I64(t, read("{" NEEDED ",\"crossOrigin\":null}"), PASSKEYDATA_E_VALUE);
    CHECK_EQ_I64(t, read("{" NEEDED ",\"topOrigin\":true}"), PASSKEYDATA_E_VALUE);
}

static void t_an_escape_in_a_value_we_read_is_refused(ctest_t *t) {
    CHECK_EQ_I64(t, read("{" TYPE "," CHALLENGE ",\"origin\":\"https:\\/\\/door.example\"}"), PASSKEYDATA_E_VALUE);
    CHECK_EQ_I64(t, read("{" TYPE "," CHALLENGE ",\"origin\":\"https://door.exampl\\u0065\"}"), PASSKEYDATA_E_VALUE);
    CHECK_EQ_I64(t, read("{" TYPE "," CHALLENGE ",\"origin\":\"\\\\\\\"\"}"), PASSKEYDATA_E_VALUE);
    CHECK_EQ_I64(t, read("{" TYPE "," CHALLENGE ",\"origin\":\"\\\\\"}"), PASSKEYDATA_E_VALUE);
    CHECK_EQ_I64(t, read("{" TYPE "," CHALLENGE ",\"origin\":\"a\\\"\"}"), PASSKEYDATA_E_VALUE);
}

static void t_unknown_keys_are_passed_over(ctest_t *t) {
    CHECK_EQ_I64(t, read("{\"a\":[1,{\"challenge\":2}],\"a\":null," NEEDED ",\"b\":{\"type\":{\"origin\":[]}}}"),
                 PASSKEYDATA_OK);
    CHECK_EQ_MEM(t, client.challenge.ptr, client.challenge.len, "AAEC", 4);
    CHECK_EQ_MEM(t, client.origin.ptr, client.origin.len, "https://door.example", 20);
    CHECK(t, !client.cross_origin && client.top_origin.ptr == NULL);
}

static void t_an_empty_top_origin_is_seen(ctest_t *t) {
    CHECK_EQ_I64(t, read("{" NEEDED ",\"topOrigin\":\"\"}"), PASSKEYDATA_OK);
    CHECK(t, client.top_origin.ptr != NULL && client.top_origin.len == 0);
}

static passkeydata_code read_challenge(core_str_t challenge) {
    char room[256];
    core_buf_t text;
    (void)core_buf_init(&text, room, sizeof room);
    core_buf_put_str(&text, core_str_from_cstr("{" TYPE "," ORIGIN ",\"challenge\":\""));
    core_buf_put_str(&text, challenge);
    core_buf_put_str(&text, core_str_from_cstr("\"}"));
    return core_buf_overflow(&text) ? PASSKEYDATA_E_ARG : read(core_buf_cstr(&text));
}

static void t_a_challenge_is_strict_base64url(ctest_t *t) {
    static const char *const refused[] = {"AAEC=", "AAE=", "AA+/", "AA E", "A", "AAECA", "AB", "AAF", "AAEC\xc3\xa9"};
    for (size_t at = 0; at < sizeof refused / sizeof refused[0]; at++) {
        CHECK_EQ_I64(t, read_challenge(core_str_from_cstr(refused[at])), PASSKEYDATA_E_BASE64);
    }
    CHECK_EQ_I64(t, read_challenge(core_str_from_cstr("-_-_AA")), PASSKEYDATA_OK);
}

static void t_a_long_challenge_is_checked_to_its_end(ctest_t *t) {
    char signs[134];
    for (size_t size = 60; size < sizeof signs; size++) {
        memset(signs, 'A', sizeof signs);
        CHECK_EQ_I64(t, read_challenge((core_str_t){signs, size}),
                     size % 4 == 1 ? PASSKEYDATA_E_BASE64 : PASSKEYDATA_OK);
        signs[size - 1] = '=';
        CHECK_EQ_I64(t, read_challenge((core_str_t){signs, size}), PASSKEYDATA_E_BASE64);
    }
}

static void t_what_is_no_json_object_is_refused(ctest_t *t) {
    CHECK_EQ_I64(t, read(""), PASSKEYDATA_E_JSON);
    CHECK_EQ_I64(t, read("[]"), PASSKEYDATA_E_JSON);
    CHECK_EQ_I64(t, read("\"type\""), PASSKEYDATA_E_JSON);
    CHECK_EQ_I64(t, read("{" NEEDED "} x"), PASSKEYDATA_E_JSON);
    CHECK_EQ_I64(t, read("\xef\xbb\xbf{" NEEDED "}"), PASSKEYDATA_E_JSON);
}

static void t_1024_bytes_are_read_and_1025_are_not(ctest_t *t) {
    static char text[PASSKEYDATA_CLIENT_MAX_BYTES + 2] = "{" NEEDED "}";
    memset(text + strlen(text), ' ', PASSKEYDATA_CLIENT_MAX_BYTES - strlen(text));
    CHECK_EQ_U64(t, strlen(text), PASSKEYDATA_CLIENT_MAX_BYTES);
    CHECK_EQ_I64(t, read(text), PASSKEYDATA_OK);
    text[PASSKEYDATA_CLIENT_MAX_BYTES] = ' ';
    CHECK_EQ_I64(t, read(text), PASSKEYDATA_E_SIZE);
}

static void t_a_missing_argument_is_refused(ctest_t *t) {
    static char scratch[PASSKEYDATA_SCRATCH_BYTES];
    core_str_t text = core_str_from_cstr("{" NEEDED "}");
    CHECK_EQ_I64(t, passkeydata_client_read(text, scratch, sizeof scratch, NULL), PASSKEYDATA_E_ARG);
    CHECK_EQ_I64(t, passkeydata_client_read(text, NULL, sizeof scratch, &client), PASSKEYDATA_E_ARG);
    CHECK_EQ_I64(t, passkeydata_client_read(text, scratch, sizeof scratch - 1, &client), PASSKEYDATA_E_ARG);
    CHECK_EQ_I64(t, passkeydata_client_read((core_str_t){NULL, 0}, scratch, sizeof scratch, &client),
                 PASSKEYDATA_E_ARG);
}

CTEST_SUITE("passkeydata_client", {"a_challenge_given_twice_is_refused", t_a_challenge_given_twice_is_refused},
            {"every_other_key_given_twice_is_refused", t_every_other_key_given_twice_is_refused},
            {"each_of_the_first_three_is_needed", t_each_of_the_first_three_is_needed},
            {"a_value_of_a_wrong_type_is_refused", t_a_value_of_a_wrong_type_is_refused},
            {"an_escape_in_a_value_we_read_is_refused", t_an_escape_in_a_value_we_read_is_refused},
            {"unknown_keys_are_passed_over", t_unknown_keys_are_passed_over},
            {"an_empty_top_origin_is_seen", t_an_empty_top_origin_is_seen},
            {"a_challenge_is_strict_base64url", t_a_challenge_is_strict_base64url},
            {"a_long_challenge_is_checked_to_its_end", t_a_long_challenge_is_checked_to_its_end},
            {"what_is_no_json_object_is_refused", t_what_is_no_json_object_is_refused},
            {"1024_bytes_are_read_and_1025_are_not", t_1024_bytes_are_read_and_1025_are_not},
            {"a_missing_argument_is_refused", t_a_missing_argument_is_refused})
