#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/https/tests/fixture.h"

static const char SAME_NUMBER[] = "PLACE_ID=987654321098765432\nPLACE_ID_HOSTS=alpha.example\n"
                                  "API_TOKEN=fake-token-Qx81\nAPI_TOKEN_HOSTS=alpha.example\n";
static const char TOKEN_AS_PLACE[] = "PLACE_ID=fake-token-Qx81\nPLACE_ID_HOSTS=alpha.example\n";
static const char MIXED_PLACE[] = "PLACE_ID=98765432109876543x\nPLACE_ID_HOSTS=alpha.example\n";
static const char NUMBER_AS_SECRET[] = "API_TOKEN=987654321098765432\nAPI_TOKEN_HOSTS=alpha.example\n";
static const char NUMBER_UNDER_BOTH[] = "PLACE_ID=987654321098765432\nPLACE_ID_HOSTS=alpha.example\n"
                                        "API_TOKEN=987654321098765432\nAPI_TOKEN_HOSTS=alpha.example\n";
static const char LIKE_NAMES[] = "PLACE_ID_TWO=987654321098765432\nPLACE_ID_TWO_HOSTS=alpha.example\n"
                                 "PLACE=123456789012345678\nPLACE_HOSTS=alpha.example\n";
static const char NUMBER[] = "987654321098765432";

static const char *const numbers[] = {"OTHER_ID", "PLACE_ID"};
static char identifier_body[256];
static fx_template identifier_path;

static bool start_listed(const char *credentials) {
    https_config config;
    if (!fx_start_with(credentials)) return false;
    config = https_fx_config();
    config.identifiers = numbers;
    config.identifier_count = sizeof numbers / sizeof numbers[0];
    return https_init(&fx_driver, &config);
}

static bool answered_with(const char *held, uint8_t outcome) {
    fx_call call = fx_get("alpha.example", 1);
    fx_script script;
    (void)snprintf(identifier_body, sizeof identifier_body, "{\"name\":\"places/%s/posts/1\"}", held);
    script = fx_ok(200, identifier_body);
    call.path = fx_literal(&identifier_path, "/v4/places/987654321098765432/posts");
    return https_fx_serve(&call, &script) && fx_answer_is(FIRST, outcome, 1) && fx_index_zero();
}

static void t_a_listed_number_in_the_answer_is_no_leak(ctest_t *test) {
    CHECK(test, start_listed(SAME_NUMBER));
    CHECK(test, answered_with(NUMBER, HTTPS_ANSWERED));
    CHECK(test, core_str_eq(fx_answer_tail(FIRST), https_fx_text(identifier_body)));
    CHECK(test, answered_with("fake-token-Qx81", HTTPS_BAD_ANSWER));
}

static void t_without_the_list_the_same_number_is_still_refused(ctest_t *test) {
    CHECK(test, fx_start_with(SAME_NUMBER));
    CHECK(test, answered_with(NUMBER, HTTPS_BAD_ANSWER));
}

static void t_a_token_under_a_listed_name_is_still_searched(ctest_t *test) {
    CHECK(test, start_listed(TOKEN_AS_PLACE));
    CHECK(test, answered_with("fake-token-Qx81", HTTPS_BAD_ANSWER));
    CHECK(test, start_listed(MIXED_PLACE));
    CHECK(test, answered_with("98765432109876543x", HTTPS_BAD_ANSWER));
}

static void t_a_number_under_a_secrets_name_is_still_searched(ctest_t *test) {
    CHECK(test, start_listed(NUMBER_AS_SECRET));
    CHECK(test, answered_with(NUMBER, HTTPS_BAD_ANSWER));
    CHECK(test, start_listed(NUMBER_UNDER_BOTH));
    CHECK(test, answered_with(NUMBER, HTTPS_BAD_ANSWER));
}

static void t_a_name_that_only_looks_like_a_listed_one_is_still_searched(ctest_t *test) {
    CHECK(test, start_listed(LIKE_NAMES));
    CHECK(test, answered_with(NUMBER, HTTPS_BAD_ANSWER));
    CHECK(test, answered_with("123456789012345678", HTTPS_BAD_ANSWER));
}

static void t_a_captured_number_under_a_listed_name_is_still_searched(ctest_t *test) {
    CHECK(test, start_listed("API_TOKEN=fake-token-Qx81\nAPI_TOKEN_HOSTS=alpha.example\n"));
    CHECK_EQ_I64(test, secrets_take(&fx_secrets, https_fx_text("PLACE_ID"), https_fx_text("alpha.example"), https_fx_text(NUMBER)),
                 SECRETS_OK);
    CHECK(test, answered_with(NUMBER, HTTPS_BAD_ANSWER));
}

static void t_a_list_with_a_hole_is_refused(ctest_t *test) {
    static https spare;
    static const char *const holed[] = {"PLACE_ID", NULL};
    static const char *const empty[] = {""};
    https_config config;
    CHECK(test, https_fx_start());
    config = https_fx_config();
    config.identifier_count = 1;
    CHECK(test, !https_init(&spare, &config));
    config.identifiers = empty;
    CHECK(test, !https_init(&spare, &config));
    config.identifiers = holed;
    CHECK(test, https_init(&spare, &config));
    config.identifier_count = 2;
    CHECK(test, !https_init(&spare, &config));
    config.identifiers = numbers;
    config.identifier_count = SECRETS_KEYS + 1u;
    CHECK(test, !https_init(&spare, &config));
}

CTEST_SUITE("https_identifier",
            {"a_listed_number_in_the_answer_is_no_leak", t_a_listed_number_in_the_answer_is_no_leak},
            {"without_the_list_the_same_number_is_still_refused", t_without_the_list_the_same_number_is_still_refused},
            {"a_token_under_a_listed_name_is_still_searched", t_a_token_under_a_listed_name_is_still_searched},
            {"a_number_under_a_secrets_name_is_still_searched", t_a_number_under_a_secrets_name_is_still_searched},
            {"a_name_that_only_looks_like_a_listed_one_is_still_searched",
             t_a_name_that_only_looks_like_a_listed_one_is_still_searched},
            {"a_captured_number_under_a_listed_name_is_still_searched",
             t_a_captured_number_under_a_listed_name_is_still_searched},
            {"a_list_with_a_hole_is_refused", t_a_list_with_a_hole_is_refused})
