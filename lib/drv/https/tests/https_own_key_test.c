#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/https/tests/store_kit.h"

enum { NUMBERS = 1 };

static const char STORE_KEY[] = "made-up-value-one-7391-abcdefgh";
static const char STORE_NUMBER[] = "417700112233";
static const char FILE_KEY[] = "line-of-the-file-3317-mnbvcxzl";
static const char OTHER_KEY[] = "never-in-the-request-9054-poiuyt";
static const char FRESH[] = "fresh-token-of-the-host-62";
static const char CREDENTIALS[] = "FILE_KEY=line-of-the-file-3317-mnbvcxzl\nFILE_KEY_HOSTS=alpha.example\n"
                                  "OTHER_KEY=never-in-the-request-9054-poiuyt\nOTHER_KEY_HOSTS=alpha.example\n"
                                  "GIVEN_TAKEN_HOSTS=alpha.example,beta.example\n";

static const keybook_rule RULES[] = {
    {.number = 1, .name = "MADE_ONE", .host_count = 1, .hosts = {"alpha.example"}, .form = KEYBOOK_FORM_LONG_KEY,
     .service = "One", .title = "Key", .hint = ""},
    {.number = 2, .name = "MADE_NUMBER", .host_count = 1, .hosts = {"alpha.example"}, .form = KEYBOOK_FORM_NUMBER,
     .service = "Two", .title = "Number", .hint = ""}};

static const char *const LISTED[NUMBERS] = {"MADE_NUMBER"};

static fx_template path_part;
static fx_template auth_part;
static fx_template rules_part;

static bool start(void) {
    if (!https_kit_start(RULES, sizeof RULES / sizeof RULES[0], CREDENTIALS)) return false;
    https_kit_made.entries[0] = (made_entry){.path = "made-one", .value = STORE_KEY, .version = 1, .there = true};
    https_kit_made.entries[1] = (made_entry){.path = "made-number", .value = STORE_NUMBER, .version = 1, .there = true};
    return true;
}

static core_str_t given_at(const char *host) {
    return secrets_taken_for_host(&fx_secrets, https_fx_text("GIVEN"), https_fx_text(host));
}

static bool captured(const char *value, uint32_t expected) {
    static char body[256];
    core_buf_t text;
    fx_script script;
    fx_call call = fx_get("alpha.example", 1);
    fx_template_begin(&rules_part);
    cred_put_name(&rules_part.writer, CRED_TAKEN, https_fx_text("GIVEN"));
    call.capture = fx_template_end(&rules_part);
    call.path = fx_secret(&path_part, "FILE_KEY");
    call.auth = fx_secret(&auth_part, "MADE_ONE");
    (void)core_buf_init(&text, body, sizeof body);
    core_buf_put_str(&text, https_fx_text("{\"GIVEN\":\""));
    core_buf_put_str(&text, https_fx_text(value));
    core_buf_put_str(&text, https_fx_text("\"}"));
    if (core_buf_overflow(&text)) return false;
    script = fx_ok(200, body);
    if (!https_fx_serve(&call, &script) || !fx_answer_is(FIRST, HTTPS_ANSWERED, 1)) return false;
    return https_fx_answer(FIRST)->captured == expected && fx_driver.used_count == 0 && fx_index_zero() && fx_work_zero();
}

static bool refused(const char *value) {
    fx_lines_begin();
    if (!captured(value, 0)) return false;
    if (strstr(fx_lines_end(), "a captured value was not kept (it is a key of the request); captured is 0") == NULL) return false;
    return given_at("alpha.example").len == 0 && given_at("beta.example").len == 0;
}

static void t_a_captured_key_of_the_request_is_not_kept(ctest_t *test) {
    CHECK(test, start());
    CHECK(test, refused(STORE_KEY));
    CHECK(test, https_kit_nothing_held(STORE_KEY));
    CHECK(test, refused(FILE_KEY));
}

static void t_any_other_captured_value_is_kept(ctest_t *test) {
    CHECK(test, start());
    CHECK(test, captured(OTHER_KEY, 1));
    CHECK(test, captured(FRESH, 1));
    CHECK(test, captured(FRESH, 1));
    CHECK(test, core_str_eq(given_at("beta.example"), https_fx_text(FRESH)));
}

static void t_too_many_keys_to_remember_keep_nothing(ctest_t *test) {
    CHECK(test, start());
    fx_driver.used_count = HTTPS_USED_KEYS - 1;
    CHECK(test, refused(FRESH));
    fx_driver.used_count = HTTPS_USED_KEYS - 2;
    CHECK(test, captured(FRESH, 1));
}

static bool echoes(uint8_t kind, const char *body) {
    const fx_script script = fx_ok(200, body);
    fx_call call = fx_get("alpha.example", 1);
    fx_template_begin(&auth_part);
    cred_put_name(&auth_part.writer, kind, https_fx_text("MADE_ONE"));
    call.auth = fx_template_end(&auth_part);
    return https_fx_serve(&call, &script);
}

static bool number_comes_back(void) {
    const fx_script script = fx_ok(200, "{\"account\":417700112233}");
    fx_call call = fx_get("alpha.example", 1);
    fx_template_begin(&auth_part);
    cred_open(&auth_part.writer, CRED_BASE64, 0);
    cred_put_name(&auth_part.writer, CRED_SECRET, https_fx_text("MADE_NUMBER"));
    cred_close(&auth_part.writer);
    call.auth = fx_template_end(&auth_part);
    return https_fx_serve(&call, &script);
}

static void t_an_identity_of_the_store_may_come_back(ctest_t *test) {
    static const char body[] = "{\"user\":\"made-up-value-one-7391-abcdefgh\"}";
    CHECK(test, start());
    CHECK(test, echoes(CRED_IDENTITY, body));
    CHECK(test, fx_answer_is(FIRST, HTTPS_ANSWERED, 1));
    CHECK(test, echoes(CRED_SECRET, body));
    CHECK(test, fx_answer_is(FIRST, HTTPS_BAD_ANSWER, 1));
}

static void t_a_listed_number_of_the_store_may_come_back(ctest_t *test) {
    https_config config;
    CHECK(test, start());
    config = https_fx_config();
    CHECK(test, number_comes_back());
    CHECK(test, fx_answer_is(FIRST, HTTPS_BAD_ANSWER, 1));
    config.identifiers = LISTED;
    config.identifier_count = NUMBERS;
    CHECK(test, https_init(&fx_driver, &config));
    CHECK(test, number_comes_back());
    CHECK(test, fx_answer_is(FIRST, HTTPS_ANSWERED, 1));
}

CTEST_SUITE("https_own_key",
            {"a_captured_key_of_the_request_is_not_kept", t_a_captured_key_of_the_request_is_not_kept},
            {"any_other_captured_value_is_kept", t_any_other_captured_value_is_kept},
            {"too_many_keys_to_remember_keep_nothing", t_too_many_keys_to_remember_keep_nothing},
            {"an_identity_of_the_store_may_come_back", t_an_identity_of_the_store_may_come_back},
            {"a_listed_number_of_the_store_may_come_back", t_a_listed_number_of_the_store_may_come_back})
