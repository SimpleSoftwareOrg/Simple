#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/keystore/tests/made_store.h"
#include "lib/drv/root/tests/fixture.h"

enum { SERVE_TURNS = 20 };

static const char ACCESS_LINES[] = "ACCESS_ISSUER=https://issuer.example\nACCESS_AUDIENCE=demo-audience\n";

static const keybook_rule RULES[] = {
    {.number = 1, .name = "MADE_ONE", .host_count = 1, .hosts = {"one.example"}, .form = KEYBOOK_FORM_LONG_KEY,
     .service = "One", .title = "Key", .hint = ""}};

static made_store made;
static bool planted;
static const keybook_rule *secrets_seen;

static const keybook_rule *rules(size_t *count) {
    *count = sizeof RULES / sizeof RULES[0];
    return RULES;
}

static uint32_t write_nothing(const keystore_news *news, unsigned char *bytes, uint32_t capacity) {
    (void)news;
    (void)bytes;
    (void)capacity;
    return 0;
}

static const root_key_store PLAN = {.rules = rules, .folder = "posting", .events = {.write = write_nothing}};

static void plant(uint32_t turn) {
    (void)turn;
    planted = fx_memory.vault.used;
    fx_memory.vault.store.token[0] = made_token[0];
}

static bool plant_early(void *context, char *problem, uint32_t capacity) {
    (void)context;
    (void)capacity;
    plant(0);
    secrets_seen = fx_memory.store.apart;
    problem[0] = '\0';
    return false;
}

static bool prepared(const root_key_store *plan) {
    static char text[512];
    core_buf_t lines;
    root_fx_reset();
    made_store_init(&made, &fx_clock);
    planted = false;
    fx_world.local = &made_sys;
    fx_world.local_context = &made;
    fx_config.key_store = plan;
    if (!core_buf_init(&lines, text, sizeof text)) return false;
    core_buf_put_str(&lines, core_str_from_cstr(ACCESS_LINES));
    core_buf_put_str(&lines, core_str_from_cstr("KEYSTORE_SOCKET=/made/up/store.sock\nKEYSTORE_ROLE="));
    core_buf_put_str(&lines, core_str_from_cstr(made_role));
    core_buf_put_str(&lines, core_str_from_cstr("\nKEYSTORE_SECRET="));
    core_buf_put_str(&lines, core_str_from_cstr(made_secret));
    core_buf_put_str(&lines, core_str_from_cstr("\n"));
    return !core_buf_overflow(&lines) && fx_write_credentials(text);
}

static bool wiped(void) {
    static const keystore zero;
    fx_memory.vault.store.wire.descriptor = 0;
    return planted && made.open == 0 && memcmp(&fx_memory.vault.store, &zero, sizeof zero) == 0;
}

static const fx_turn_ops plant_ops = {.on_turn = plant};

static void t_a_stopped_program_has_wiped_the_store(ctest_t *test) {
    CHECK(test, prepared(&PLAN));
    fx_on_turn = &plant_ops;
    CHECK_EQ_I64(test, fx_serve(SERVE_TURNS), ROOT_EXIT_OK);
    CHECK(test, made.asked[MADE_SEAL] > 0);
    CHECK(test, wiped());
}

static void t_a_start_that_fails_has_wiped_the_store(ctest_t *test) {
    CHECK(test, prepared(&PLAN));
    fx_config.check = plant_early;
    CHECK_EQ_I64(test, fx_serve(SERVE_TURNS), ROOT_EXIT_FAILED);
    CHECK(test, wiped());
}

static void t_a_program_that_knows_no_store_refuses_the_lines(ctest_t *test) {
    CHECK(test, prepared(NULL));
    CHECK_EQ_I64(test, fx_serve(SERVE_TURNS), ROOT_EXIT_FAILED);
    CHECK_EQ_U64(test, fx_said_count("the credentials file names a key store, and this program has no use for one"), 1);
    CHECK_EQ_U64(test, fx_said_count(made_role) + fx_said_count(made_secret), 0);
}

static void t_the_rules_of_the_store_reach_the_secrets(ctest_t *test) {
    CHECK(test, prepared(&PLAN));
    fx_config.check = plant_early;
    CHECK(test, fx_config.key_page == NULL);
    CHECK_EQ_I64(test, fx_serve(SERVE_TURNS), ROOT_EXIT_FAILED);
    CHECK(test, secrets_seen == RULES);
}

CTEST_SUITE("root_key_store",
            {"a_stopped_program_has_wiped_the_store", t_a_stopped_program_has_wiped_the_store},
            {"a_start_that_fails_has_wiped_the_store", t_a_start_that_fails_has_wiped_the_store},
            {"a_program_that_knows_no_store_refuses_the_lines", t_a_program_that_knows_no_store_refuses_the_lines},
            {"the_rules_of_the_store_reach_the_secrets", t_the_rules_of_the_store_reach_the_secrets})
