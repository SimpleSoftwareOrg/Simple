#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/https/tests/fixture.h"
#include "lib/drv/keystore/tests/made_store.h"

enum { FAULTS = 7, ENDINGS = 6, SLOW_MS = 100 };

static const char KEY_ONE[] = "made-up-value-one-7391-abcdefgh";
static const char KEY_TWO[] = "other-made-up-key-5520-zyxwvuts";
static const char KEY_NEW[] = "replacement-value-8846-qwertyui";
static const char KEY_FILE[] = "line-of-the-file-3317-mnbvcxzl";
static const char CREDENTIALS[] = "MADE_ONE=line-of-the-file-3317-mnbvcxzl\nMADE_ONE_HOSTS=alpha.example\n";

static const keybook_rule RULES[MADE_ENTRIES] = {
    {.number = 1, .name = "MADE_ONE", .host_count = 1, .hosts = {"alpha.example"}, .form = KEYBOOK_FORM_LONG_KEY,
     .service = "One", .title = "Key", .hint = ""},
    {.number = 2, .name = "MADE_TWO", .host_count = 1, .hosts = {"alpha.example"}, .form = KEYBOOK_FORM_LONG_KEY,
     .service = "Two", .title = "Key", .hint = ""},
    {.number = 3, .name = "MADE_GONE", .host_count = 1, .hosts = {"alpha.example"}, .form = KEYBOOK_FORM_LONG_KEY,
     .service = "Three", .title = "Key", .hint = ""}};

typedef struct ending {
    https_outcome outcome;
    uint8_t exchanged;
    size_t claimed_len;
    const char *body;
    uint8_t answer;
} ending;

static const ending ENDED[ENDINGS] = {{HTTPS_ANSWERED, 1, 0, "{}", HTTPS_ANSWERED},
                                      {HTTPS_TIMEOUT, 1, 0, "", HTTPS_TIMEOUT},
                                      {HTTPS_UNREACHABLE, 0, 0, "", HTTPS_UNREACHABLE},
                                      {HTTPS_UNREACHABLE, 1, 0, "", HTTPS_UNREACHABLE},
                                      {HTTPS_ANSWERED, 1, HTTPS_BODY_MAX + 1u, "{}", HTTPS_TOO_LARGE},
                                      {HTTPS_ANSWERED, 1, 0, "made-up-value-one-7391-abcdefgh", HTTPS_BAD_ANSWER}};

static keystore store;
static made_store made;
static fx_template path_part;
static fx_template auth_part;

static uint32_t write_nothing(const keystore_news *news, unsigned char *bytes, uint32_t capacity) {
    (void)news;
    (void)bytes;
    (void)capacity;
    return 0;
}

static bool start(void) {
    keystore_config config = {.host = &https_fx_host, .sys = &made_sys, .sys_context = &made,
                              .mono = simclock_port(&https_fx_clock), .wall = simclock_wall_port(&https_fx_clock),
                              .socket = core_str_from_cstr("/made/up/store.sock"), .folder = core_str_from_cstr("posting"),
                              .role = core_str_from_cstr(made_role), .secret = core_str_from_cstr(made_secret),
                              .rules = RULES, .rule_count = MADE_ENTRIES, .events = {.write = write_nothing}};
    https_fx_keystore = &store;
    if (!fx_start_with(CREDENTIALS)) return false;
    made_store_init(&made, &https_fx_clock);
    made.entries[0] = (made_entry){.path = "made-one", .value = KEY_ONE, .version = 1, .there = true};
    made.entries[1] = (made_entry){.path = "made-two", .value = KEY_TWO, .version = 1, .there = true};
    made.entries[2] = (made_entry){.path = "made-gone", .value = "", .version = 1, .there = true};
    return keystore_init(&store, &config);
}

static bool nothing_held(const char *key) {
    const core_str_t value = https_fx_text(key);
    if (fx_driver_holds(value) || fx_logged(value) || fx_stored_holds(value)) return false;
    return !fx_holds_run((const unsigned char *)&store, sizeof store, value) && fx_index_zero() && fx_work_zero();
}

static bool ask(const char *host, const char *name, const fx_script *script) {
    fx_call call = fx_get(host, 1);
    call.auth = fx_secret(&auth_part, name);
    return https_fx_serve(&call, script);
}

static bool sent(const char *key) {
    const fx_script script = fx_ok(200, "{}");
    if (!ask("alpha.example", "MADE_ONE", &script) || !fx_answer_is(FIRST, HTTPS_ANSWERED, 1)) return false;
    return core_str_eq(fx_wire.authorization, https_fx_text(key));
}

static void t_two_requests_ask_twice_and_no_key_is_held_between(ctest_t *test) {
    CHECK(test, start());
    CHECK(test, sent(KEY_ONE));
    CHECK_EQ_U64(test, made.asked[MADE_VALUE], 1);
    CHECK(test, nothing_held(KEY_ONE));
    CHECK(test, sent(KEY_ONE));
    CHECK_EQ_U64(test, made.asked[MADE_VALUE], 2);
    CHECK(test, nothing_held(KEY_ONE));
}

static void t_a_replaced_key_is_in_the_next_request(ctest_t *test) {
    CHECK(test, start());
    CHECK(test, sent(KEY_ONE));
    made.entries[0].value = KEY_NEW;
    made.entries[0].version = 2;
    CHECK(test, sent(KEY_NEW));
    CHECK(test, nothing_held(KEY_NEW));
}

static void t_one_request_asks_once_for_each_key(ctest_t *test) {
    const fx_script script = fx_ok(200, "{}");
    fx_call call;
    CHECK(test, start());
    call = fx_get("alpha.example", 1);
    call.path = fx_secret(&path_part, "MADE_ONE");
    call.auth = fx_secret(&auth_part, "MADE_ONE");
    CHECK(test, https_fx_serve(&call, &script));
    CHECK_EQ_U64(test, made.asked[MADE_VALUE], 1);
    CHECK(test, core_str_eq(fx_wire.path, fx_wire.authorization));
    call.auth = fx_secret(&auth_part, "MADE_TWO");
    CHECK(test, https_fx_serve(&call, &script));
    CHECK_EQ_U64(test, made.asked[MADE_VALUE], 3);
    CHECK(test, core_str_eq(fx_wire.authorization, https_fx_text(KEY_TWO)));
    CHECK(test, nothing_held(KEY_ONE) && nothing_held(KEY_TWO));
}

static void t_another_host_gets_nothing(ctest_t *test) {
    const fx_script script = fx_ok(200, "{}");
    CHECK(test, start());
    CHECK(test, ask("beta.example", "MADE_ONE", &script));
    CHECK(test, fx_answer_is(FIRST, HTTPS_NO_SECRET, 0));
    CHECK_EQ_U64(test, fx_wire.exchanges, 0);
    CHECK_EQ_U64(test, made.asked[MADE_LOGIN] + made.asked[MADE_VALUE], 0);
}

static bool dropped(const char *body) {
    const fx_script script = fx_ok(200, body);
    if (!ask("alpha.example", "MADE_ONE", &script)) return false;
    return fx_answer_is(FIRST, HTTPS_BAD_ANSWER, 1) && fx_answer_tail(FIRST).len == 0 && nothing_held(KEY_ONE);
}

static void t_an_echoed_key_is_dropped(ctest_t *test) {
    const fx_script script = fx_ok(200, "{\"mac\":\"value-one-7391\"}");
    fx_call call;
    CHECK(test, start());
    CHECK(test, dropped("{\"token\":\"made-up-value-one-7391-abcdefgh\"}"));
    CHECK(test, dropped("{\"part\":\"value-one-7391\"}"));
    call = fx_get("alpha.example", 1);
    fx_template_begin(&auth_part);
    cred_open(&auth_part.writer, CRED_BASE64, 0);
    cred_put_name(&auth_part.writer, CRED_SECRET, https_fx_text("MADE_ONE"));
    cred_close(&auth_part.writer);
    call.auth = fx_template_end(&auth_part);
    CHECK(test, https_fx_serve(&call, &script));
    CHECK(test, fx_answer_is(FIRST, HTTPS_BAD_ANSWER, 1) && nothing_held(KEY_ONE));
}

typedef struct fault_row {
    const char *name;
    const char *said;
    made_fault fault;
    uint8_t answer;
    bool sealed;
    bool down;
    bool refuses_login;
    bool refuses_name;
} fault_row;

static const fault_row FAULT_ROWS[FAULTS] = {
    {.name = "MADE_ONE", .said = "gave no MADE_ONE (locked)", .answer = HTTPS_KEY_LOCKED, .sealed = true},
    {.name = "MADE_ONE", .said = "(no answer)", .answer = HTTPS_KEY_AWAY, .down = true},
    {.name = "MADE_ONE", .said = "(no answer)", .answer = HTTPS_KEY_AWAY, .fault = MADE_SILENT},
    {.name = "MADE_ONE", .said = "(it refuses us)", .answer = HTTPS_KEY_AWAY, .refuses_login = true},
    {.name = "MADE_ONE", .said = "(it refuses us)", .answer = HTTPS_KEY_AWAY, .refuses_name = true},
    {.name = "MADE_ONE", .said = "(a bad answer)", .answer = HTTPS_KEY_AWAY, .fault = MADE_NOT_JSON},
    {.name = "MADE_GONE", .said = "gave no MADE_GONE (no such key for this host)", .answer = HTTPS_NO_SECRET}};

static bool nothing_sent(const fault_row *row) {
    const fx_script script = fx_ok(200, "{}");
    bool asked;
    if (!start()) return false;
    made.sealed = row->sealed;
    made.down = row->down;
    made.refuses_login = row->refuses_login;
    made.entries[0].refused = row->refuses_name;
    made.fault = row->fault;
    made.fault_at = MADE_VALUE;
    fx_lines_begin();
    asked = ask("alpha.example", row->name, &script);
    if (strstr(fx_lines_end(), row->said) == NULL) return false;
    return asked && fx_answer_is(FIRST, row->answer, 0) && fx_wire.exchanges == 0 && nothing_held(KEY_ONE);
}

static void t_a_store_without_a_key_sends_nothing(ctest_t *test) {
    for (uint32_t row = 0; row < FAULTS; row++) CHECK(test, nothing_sent(&FAULT_ROWS[row]));
}

static void t_a_burst_that_a_slow_store_cannot_serve_waits(ctest_t *test) {
    const fx_script script = fx_ok(200, "{}");
    uint32_t served = 0;
    uint32_t away = 0;
    CHECK(test, start());
    made.slow_ms = SLOW_MS;
    for (uint32_t request = 0; request < HTTPS_QUEUE; request++) {
        CHECK(test, ask("alpha.example", "MADE_ONE", &script));
        if (fx_answer_is(FIRST, HTTPS_ANSWERED, 1)) served += 1;
        if (fx_answer_is(FIRST, HTTPS_KEY_AWAY, 0)) away += 1;
        CHECK(test, nothing_held(KEY_ONE));
    }
    CHECK(test, served > 0 && away > 0);
    CHECK_EQ_U64(test, served + away, HTTPS_QUEUE);
}

static void t_every_ending_leaves_no_key(ctest_t *test) {
    for (uint32_t row = 0; row < ENDINGS; row++) {
        fx_script script = fx_ok(200, ENDED[row].body);
        script.outcome = ENDED[row].outcome;
        script.exchanged = ENDED[row].exchanged;
        script.claimed_len = ENDED[row].claimed_len;
        CHECK(test, start());
        CHECK(test, ask("alpha.example", "MADE_ONE", &script));
        CHECK(test, fx_answer_is(FIRST, ENDED[row].answer, ENDED[row].exchanged));
        CHECK(test, nothing_held(KEY_ONE));
    }
}

static void t_a_second_key_that_fails_leaves_no_first_key(ctest_t *test) {
    const fx_script script = fx_ok(200, "{}");
    fx_call call;
    CHECK(test, start());
    call = fx_get("alpha.example", 1);
    call.path = fx_secret(&path_part, "MADE_ONE");
    call.auth = fx_secret(&auth_part, "MADE_GONE");
    CHECK(test, https_fx_serve(&call, &script));
    CHECK(test, fx_answer_is(FIRST, HTTPS_NO_SECRET, 0));
    CHECK_EQ_U64(test, fx_wire.exchanges, 0);
    CHECK(test, nothing_held(KEY_ONE));
}

static void t_a_request_has_room_for_four_keys(ctest_t *test) {
    const fx_script script = fx_ok(200, "{}");
    CHECK(test, start());
    fx_driver.fetched_count = HTTPS_STORE_KEYS;
    CHECK(test, ask("alpha.example", "MADE_ONE", &script));
    CHECK(test, fx_answer_is(FIRST, HTTPS_NO_SECRET, 0));
    CHECK_EQ_U64(test, made.asked[MADE_VALUE], 0);
    CHECK(test, sent(KEY_ONE));
}

static void t_a_line_of_the_file_counts_only_without_a_store(ctest_t *test) {
    CHECK(test, start());
    CHECK(test, sent(KEY_ONE));
    https_fx_keystore = NULL;
    CHECK(test, fx_start_with(CREDENTIALS));
    CHECK(test, sent(KEY_FILE));
    CHECK_EQ_U64(test, made.asked[MADE_VALUE], 1);
}

CTEST_SUITE("https_store",
            {"two_requests_ask_twice_and_no_key_is_held_between", t_two_requests_ask_twice_and_no_key_is_held_between},
            {"a_replaced_key_is_in_the_next_request", t_a_replaced_key_is_in_the_next_request},
            {"one_request_asks_once_for_each_key", t_one_request_asks_once_for_each_key},
            {"another_host_gets_nothing", t_another_host_gets_nothing},
            {"an_echoed_key_is_dropped", t_an_echoed_key_is_dropped},
            {"a_store_without_a_key_sends_nothing", t_a_store_without_a_key_sends_nothing},
            {"a_burst_that_a_slow_store_cannot_serve_waits", t_a_burst_that_a_slow_store_cannot_serve_waits},
            {"every_ending_leaves_no_key", t_every_ending_leaves_no_key},
            {"a_second_key_that_fails_leaves_no_first_key", t_a_second_key_that_fails_leaves_no_first_key},
            {"a_request_has_room_for_four_keys", t_a_request_has_room_for_four_keys},
            {"a_line_of_the_file_counts_only_without_a_store", t_a_line_of_the_file_counts_only_without_a_store})
