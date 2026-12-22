#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/media/tests/mediakit.h"
#include "lib/drv/webhead/webhead.h"

static unsigned char scratch[EDGETOKEN_SCRATCH_BYTES];
static edgetoken_result_t result;
static webhead_fields fields;
static char email[EDGETOKEN_EMAIL_BYTES];
static uint16_t email_len;

static uint16_t webhead_checked(const char *token, const edgetoken_config_t *config) {
    webhead_signer signer = {.keys = mediakit_keys(), .config = config, .now_utc = MEDIAKIT_NOW, .scratch = scratch,
                             .scratch_cap = sizeof scratch, .result = &result};
    memset(&fields, 0, sizeof fields);
    memset(email, 0, sizeof email);
    email_len = 0;
    memset(&result, 7, sizeof result);
    memset(scratch, 7, sizeof scratch);
    if (token != NULL) {
        fields.field[WEBHEAD_FIELD_TOKEN] = (webhead_field){.value = {.bytes = mediakit_bytes(token), .len = strlen(token)}, .count = 1};
    }
    return webhead_token_check(&signer, &fields, email, &email_len);
}

static bool webhead_token_zeroed(void) {
    const unsigned char *bytes = NULL;
    const edgetoken_result_t *place = &result;
    memcpy(&bytes, &place, sizeof bytes);
    for (size_t index = 0; index < sizeof result; index++) {
        if (bytes[index] != 0) return false;
    }
    for (size_t index = 0; index < sizeof scratch; index++) {
        if (scratch[index] != 0) return false;
    }
    return true;
}

static void t_webhead_a_person_token_gives_the_email_and_is_zeroed(ctest_t *test) {
    CHECK_EQ_U64(test, webhead_checked(mediakit_email_token, &mediakit_site()->token), 0);
    CHECK_EQ_U64(test, email_len, strlen(mediakit_email));
    CHECK_EQ_STR(test, email, mediakit_email);
    CHECK(test, webhead_token_zeroed());
}

static void t_webhead_no_token_is_401(ctest_t *test) {
    CHECK_EQ_U64(test, webhead_checked(NULL, &mediakit_site()->token), 401);
    CHECK_EQ_U64(test, email_len, 0);
    CHECK_EQ_U64(test, webhead_checked("not.a.token", &mediakit_site()->token), 401);
    CHECK(test, webhead_token_zeroed());
}

static void t_webhead_a_token_for_another_audience_is_401(ctest_t *test) {
    edgetoken_config_t other = mediakit_site()->token;
    other.audience = core_str_from_cstr("another-audience");
    CHECK_EQ_U64(test, webhead_checked(mediakit_email_token, &other), 401);
    CHECK_EQ_U64(test, email_len, 0);
    CHECK(test, webhead_token_zeroed());
}

static void t_webhead_a_service_token_is_403(ctest_t *test) {
    CHECK_EQ_U64(test, webhead_checked(mediakit_service_token, &mediakit_site()->token), 403);
    CHECK_EQ_U64(test, email_len, 0);
    CHECK(test, webhead_token_zeroed());
}

CTEST_SUITE("webhead_token",
            {"a_person_token_gives_the_email_and_is_zeroed", t_webhead_a_person_token_gives_the_email_and_is_zeroed},
            {"no_token_is_401", t_webhead_no_token_is_401},
            {"a_token_for_another_audience_is_401", t_webhead_a_token_for_another_audience_is_401},
            {"a_service_token_is_403", t_webhead_a_service_token_is_403})
