#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/pageserve/tests/pageserve_kit.h"
#include "lib/sim/hostsim/hostsim.h"

enum {
    PRESS_EDGE_RAW = PAGESERVE_PRESS_BODY_MAX + 3072,
    PRESS_EDGE_BODY = PAGESERVE_PRESS_BODY_MAX + 16,
    PRESS_EDGE_OVERFLOW = PAGESERVE_TEXT_BYTES + 4,
    PRESS_EDGE_CHUNK = 2048,
    PRESS_EDGE_STEP_MS = 50
};

typedef struct press_edge_state {
    uint32_t begins;
    uint32_t steps;
    uint32_t drops;
    uint32_t steps_needed;
    pageserve_step ends;
    bool refuses;
    bool empty_done;
    size_t step_bytes;
    pageserve_press last;
    char tap[PRESSBODY_TAP_MAX + 1];
    char thing[PRESSBODY_THING_MAX + 1];
    char seen[PRESSBODY_SEEN_MAX + 1];
    char email[EDGETOKEN_EMAIL_BYTES + 1];
    uint8_t reserved[2];
} press_edge_state;

static press_edge_state press_edge_taker;
static core_str_t press_edge_viewer;
static char press_edge_raw[PRESS_EDGE_RAW];
static char press_edge_body[PRESS_EDGE_BODY];

static const char PRESS_EDGE_OK_BODY[] = "{\"yes\":\"00112233445566778899aabbccddeeff\"}";
static const char PRESS_EDGE_TAP_BODY[] =
    "{\"tap\":\"bar.save\",\"thing\":\"tbl:1\",\"seen\":\"v2\",\"number\":\"0102030405060708090a0b0c0d0e0f10\"}";
static const char PRESS_EDGE_ANSWER[] = "{\"outcome\":\"done\"}";
static const char PRESS_EDGE_UNKNOWN[] = "{\"outcome\":\"unknown\"}";
static const char PRESS_EDGE_BAD_BODY[] = "{\"bad\":1}";

static void press_edge_keep(core_str_t text, char *dest, size_t cap) {
    memset(dest, 0, cap);
    if (text.len > 0 && text.len < cap) memcpy(dest, text.ptr, text.len);
}

static bool press_edge_begin(void *context, const pageserve_press *press) {
    press_edge_state *state = context;
    state->begins++;
    state->last = *press;
    press_edge_keep(press->tap, state->tap, sizeof state->tap);
    press_edge_keep(press->thing, state->thing, sizeof state->thing);
    press_edge_keep(press->seen, state->seen, sizeof state->seen);
    press_edge_keep(press->email, state->email, sizeof state->email);
    return !state->refuses;
}

static pageserve_step press_edge_step(void *context, const pageserve_press_handle *handle, pageserve_press_answer *answer) {
    press_edge_state *state = context;
    answer->handle = *handle;
    state->steps++;
    for (size_t index = 0; index < state->step_bytes; index++) core_buf_put_char(answer->text, 'a');
    if (state->steps < state->steps_needed) return state->ends == PAGESERVE_WAITS ? PAGESERVE_WAITS : PAGESERVE_MORE;
    if (state->step_bytes == 0 && state->ends == PAGESERVE_DONE && !state->empty_done) {
        core_buf_put_str(answer->text, core_str_from_cstr(PRESS_EDGE_ANSWER));
    }
    return state->ends;
}

static void press_edge_drop(void *context, const pageserve_press_handle *handle) {
    press_edge_state *state = context;
    (void)handle;
    state->drops++;
}

static void press_edge_reset(void) {
    memset(&press_edge_taker, 0, sizeof press_edge_taker);
    press_edge_taker.steps_needed = 1;
    press_edge_taker.ends = PAGESERVE_DONE;
}

static const pageserve_presses_ops press_edge_ops = {
    .begin = press_edge_begin, .step = press_edge_step, .drop = press_edge_drop};

static bool press_edge_start(void) {
    press_edge_reset();
    if (!pageserve_kit_start()) return false;
    pageserve_kit_driver.config.presses = (pageserve_presses){.context = &press_edge_taker, .ops = &press_edge_ops};
    return true;
}

static size_t press_edge_head(const char *method, const char *token_name, const char *type, size_t body_len) {
    int32_t written;
    if (type == NULL) {
        written = snprintf(press_edge_raw, sizeof press_edge_raw,
                           "%s /press HTTP/1.1\r\nHost: pages.example.org\r\nOrigin: https://pages.example.org\r\n"
                           "Sec-Fetch-Site: same-origin\r\nCf-Access-Jwt-Assertion: %s\r\nContent-Length: %zu\r\n\r\n",
                           method, pageserve_kit_token(token_name), body_len);
    } else {
        written = snprintf(press_edge_raw, sizeof press_edge_raw,
                           "%s /press HTTP/1.1\r\nHost: pages.example.org\r\nOrigin: https://pages.example.org\r\n"
                           "Sec-Fetch-Site: same-origin\r\nCf-Access-Jwt-Assertion: %s\r\n"
                           "Content-Type: %s\r\nContent-Length: %zu\r\n\r\n",
                           method, pageserve_kit_token(token_name), type, body_len);
    }
    return written > 0 && (size_t)written < sizeof press_edge_raw ? (size_t)written : 0;
}

static size_t press_edge_request(const char *token_name, const char *body) {
    size_t body_len = strlen(body);
    size_t head_len = press_edge_head("POST", token_name, "application/json", body_len);
    if (head_len == 0 || head_len + body_len >= sizeof press_edge_raw) return 0;
    memcpy(press_edge_raw + head_len, body, body_len);
    return head_len + body_len;
}

static void press_edge_finish(pageserve_kit_client *client) {
    client->gone = true;
    pageserve_kit_turns(1);
    pageserve_kit_net_forget();
}

typedef struct press_edge_pair {
    pageserve_kit_client *first;
    pageserve_kit_client *second;
} press_edge_pair;

static press_edge_pair press_edge_both(const char *body, size_t missing) {
    press_edge_pair pair;
    pair.first = pageserve_kit_connect(press_edge_raw, press_edge_request("page01", body) - missing);
    pair.second = pageserve_kit_connect(press_edge_raw, press_edge_request("page02", body) - missing);
    return pair;
}

static uint32_t press_edge_send_and_read(size_t len, uint32_t turns) {
    pageserve_kit_client *client = pageserve_kit_connect(press_edge_raw, len);
    uint32_t status;
    if (client == NULL) return 0;
    pageserve_kit_turns(turns);
    status = pageserve_kit_status(client);
    press_edge_finish(client);
    return status;
}

static void press_edge_check_status_codes(ctest_t *test) {
    static const char *const methods[] = {"GET", "HEAD", "PUT"};
    pageserve_kit_client *client;
    CHECK(test, press_edge_start());
    CHECK_EQ_U64(test, press_edge_send_and_read(press_edge_head("POST", "page01", "text/plain", 42), 3), 415);
    CHECK_EQ_U64(test, press_edge_send_and_read(press_edge_head("POST", "page01", "application/json; charset=utf-8", 42), 3), 415);
    CHECK_EQ_U64(test, press_edge_send_and_read(press_edge_head("POST", "page01", NULL, 42), 3), 415);
    CHECK_EQ_U64(test, press_edge_send_and_read(press_edge_head("POST", "page01", "application/json", PAGESERVE_PRESS_BODY_MAX + 1), 3), 413);
    memset(press_edge_body, ' ', PAGESERVE_PRESS_BODY_MAX);
    press_edge_body[PAGESERVE_PRESS_BODY_MAX] = '\0';
    CHECK_EQ_U64(test, press_edge_send_and_read(press_edge_request("page01", press_edge_body), 3), 400);
    for (size_t index = 0; index < sizeof methods / sizeof methods[0]; index++) {
        client = pageserve_kit_connect(press_edge_raw, press_edge_head(methods[index], "page01", "application/json", 42));
        pageserve_kit_turns(3);
        CHECK_EQ_U64(test, pageserve_kit_status(client), 405);
        CHECK(test, pageserve_kit_says(client, "\r\nAllow: POST\r\n"));
        press_edge_finish(client);
    }
    CHECK_EQ_U64(test, press_edge_taker.begins, 0);
}

static void press_edge_off_is_404_for_every_method(ctest_t *test) {
    static const char *const methods[] = {"GET", "HEAD", "POST", "PUT"};
    CHECK(test, pageserve_kit_start());
    for (size_t index = 0; index < sizeof methods / sizeof methods[0]; index++) {
        CHECK_EQ_U64(test, press_edge_send_and_read(press_edge_head(methods[index], "page01", "application/json", 42), 3), 404);
    }
}

static void press_edge_viewer_before_body_read(ctest_t *test) {
    size_t head_len;
    pageserve_kit_client *client;
    CHECK(test, press_edge_start());
    pageserve_kit_driver.config.signin.site.token.audience = hostsim_setting("audience");
    press_edge_viewer = hostsim_setting("reader_client_id");
    pageserve_kit_driver.config.signin.site.viewer = &press_edge_viewer;
    head_len = press_edge_head("POST", "service_reader", "application/json", 42);
    client = pageserve_kit_connect(press_edge_raw, head_len);
    pageserve_kit_turns(2);
    CHECK_EQ_U64(test, pageserve_kit_status(client), 403);
    CHECK_EQ_U64(test, client->taken, head_len);
    CHECK_EQ_U64(test, pageserve_kit_asked.persons, 0);
    press_edge_finish(client);
    head_len = press_edge_head("GET", "service_reader", "application/json", 42);
    CHECK_EQ_U64(test, press_edge_send_and_read(head_len, 2), 403);
    CHECK_EQ_U64(test, pageserve_kit_asked.persons, 0);
    CHECK_EQ_U64(test, press_edge_taker.begins, 0);
}

static void press_edge_unknown_before_body_read(ctest_t *test) {
    static const uint8_t standings[] = {PAGESERVE_NOBODY, PAGESERVE_LEFT, PAGESERVE_PAUSED};
    size_t head_len;
    pageserve_kit_client *client;
    CHECK(test, press_edge_start());
    for (size_t index = 0; index < sizeof standings; index++) {
        pageserve_kit_asked.person.standing = standings[index];
        head_len = press_edge_head("POST", "page01", "application/json", 42);
        client = pageserve_kit_connect(press_edge_raw, head_len);
        pageserve_kit_turns(2);
        CHECK_EQ_U64(test, pageserve_kit_status(client), 403);
        CHECK_EQ_U64(test, client->taken, head_len);
        press_edge_finish(client);
    }
    CHECK_EQ_U64(test, press_edge_taker.begins, 0);
}

static void press_edge_wrong_fields_count_in_rate(ctest_t *test) {
    pageserve_kit_client *client;
    CHECK(test, press_edge_start());
    for (uint32_t round = 0; round < 89; round++) {
        CHECK_EQ_U64(test, press_edge_send_and_read(press_edge_head("POST", "page01", "text/plain", 42), 3), 415);
    }
    CHECK_EQ_U64(test, press_edge_send_and_read(press_edge_head("POST", "page01", "application/json", PAGESERVE_PRESS_BODY_MAX + 1), 3), 413);
    client = pageserve_kit_connect(press_edge_raw, press_edge_request("page01", PRESS_EDGE_OK_BODY));
    pageserve_kit_turns(3);
    CHECK_EQ_U64(test, pageserve_kit_status(client), 429);
    CHECK(test, pageserve_kit_says(client, "\r\nRetry-After: 10\r\n"));
    press_edge_finish(client);
    CHECK_EQ_U64(test, press_edge_taker.begins, 0);
}

static void press_edge_full_places_count_in_rate(ctest_t *test) {
    press_edge_pair pair;
    size_t len;
    CHECK(test, press_edge_start());
    pair = press_edge_both(PRESS_EDGE_OK_BODY, 5u);
    pageserve_kit_turns(2);
    len = press_edge_request("page03", PRESS_EDGE_OK_BODY);
    for (uint32_t round = 0; round < 90; round++) {
        CHECK_EQ_U64(test, press_edge_send_and_read(len, 2), 503);
    }
    CHECK_EQ_U64(test, press_edge_send_and_read(len, 2), 429);
    pair.first->gone = true;
    pair.second->gone = true;
    pageserve_kit_turns(1);
    CHECK_EQ_U64(test, press_edge_taker.begins, 0);
}

static void press_edge_two_more_succeed(ctest_t *test) {
    press_edge_pair pair;
    press_edge_reset();
    pair = press_edge_both(PRESS_EDGE_OK_BODY, 0);
    pageserve_kit_turns(4);
    CHECK_EQ_U64(test, pageserve_kit_status(pair.first), 200);
    CHECK_EQ_U64(test, pageserve_kit_status(pair.second), 200);
    CHECK(test, pageserve_kit_body_is(pair.first, PRESS_EDGE_ANSWER));
    CHECK(test, pageserve_kit_body_is(pair.second, PRESS_EDGE_ANSWER));
}

static void press_edge_places_freed_after_body_and_bad_body(ctest_t *test) {
    press_edge_pair pair;
    CHECK(test, press_edge_start());
    pair = press_edge_both(PRESS_EDGE_BAD_BODY, 0);
    pageserve_kit_turns(2);
    CHECK_EQ_U64(test, pageserve_kit_status(pair.first), 400);
    CHECK_EQ_U64(test, pageserve_kit_status(pair.second), 400);
    press_edge_two_more_succeed(test);
    pair.first->gone = true;
    pair.second->gone = true;
    pageserve_kit_turns(1);
    press_edge_reset();
    pair = press_edge_both(PRESS_EDGE_OK_BODY, 5u);
    pageserve_kit_turns(2);
    pair.first->gone = true;
    pair.second->gone = true;
    pageserve_kit_turns(1);
    CHECK_EQ_U64(test, press_edge_taker.begins, 0);
    CHECK_EQ_U64(test, press_edge_taker.drops, 0);
    press_edge_two_more_succeed(test);
}

static void press_edge_places_freed_after_work_cut(ctest_t *test) {
    press_edge_pair pair;
    CHECK(test, press_edge_start());
    press_edge_taker.steps_needed = 5;
    press_edge_taker.ends = PAGESERVE_WAITS;
    pair = press_edge_both(PRESS_EDGE_OK_BODY, 0);
    pageserve_kit_turns(2);
    pair.first->gone = true;
    pair.second->gone = true;
    pageserve_kit_turns(1);
    CHECK_EQ_U64(test, press_edge_taker.begins, 2);
    CHECK_EQ_U64(test, press_edge_taker.drops, 2);
    press_edge_two_more_succeed(test);
}

static void press_edge_places_freed_after_late(ctest_t *test) {
    press_edge_pair pair;
    CHECK(test, press_edge_start());
    press_edge_taker.steps_needed = 5;
    press_edge_taker.ends = PAGESERVE_WAITS;
    pair = press_edge_both(PRESS_EDGE_OK_BODY, 0);
    pageserve_kit_turns(2);
    pageserve_kit_wait(5000);
    pageserve_kit_turns(2);
    CHECK_EQ_U64(test, pageserve_kit_status(pair.first), 200);
    CHECK_EQ_U64(test, pageserve_kit_status(pair.second), 200);
    CHECK(test, pageserve_kit_body_is(pair.first, PRESS_EDGE_UNKNOWN));
    CHECK(test, pageserve_kit_body_is(pair.second, PRESS_EDGE_UNKNOWN));
    CHECK_EQ_U64(test, press_edge_taker.drops, 2);
    press_edge_two_more_succeed(test);
}

static void press_edge_places_freed_after_restart(ctest_t *test) {
    press_edge_pair pair;
    CHECK(test, press_edge_start());
    press_edge_taker.steps_needed = 5;
    press_edge_taker.ends = PAGESERVE_WAITS;
    pair = press_edge_both(PRESS_EDGE_OK_BODY, 0);
    pageserve_kit_turns(2);
    CHECK(test, pageserve_kit_restart());
    pageserve_kit_turns(1);
    CHECK_EQ_U64(test, press_edge_taker.begins, 2);
    CHECK_EQ_U64(test, press_edge_taker.drops, 2);
    CHECK(test, pair.first->closed && pair.second->closed);
    press_edge_two_more_succeed(test);
}

static void press_edge_places_freed_after_waiting_cut(ctest_t *test) {
    press_edge_pair pair;
    CHECK(test, press_edge_start());
    press_edge_taker.steps_needed = 5;
    pair = press_edge_both(PRESS_EDGE_OK_BODY, 0);
    pageserve_kit_turns(1);
    pair.second->gone = true;
    pageserve_kit_turns(1);
    CHECK_EQ_U64(test, press_edge_taker.begins, 1);
    CHECK_EQ_U64(test, press_edge_taker.drops, 0);
    pair.first->gone = true;
    pageserve_kit_turns(1);
    CHECK_EQ_U64(test, press_edge_taker.drops, 1);
    press_edge_two_more_succeed(test);
}

static void press_edge_check_unknown(ctest_t *test, uint32_t want_begins, uint32_t want_drops) {
    pageserve_kit_client *client = pageserve_kit_connect(press_edge_raw, press_edge_request("page01", PRESS_EDGE_OK_BODY));
    pageserve_kit_turns(3);
    CHECK_EQ_U64(test, pageserve_kit_status(client), 200);
    CHECK(test, pageserve_kit_body_is(client, PRESS_EDGE_UNKNOWN));
    CHECK_EQ_U64(test, press_edge_taker.begins, want_begins);
    CHECK_EQ_U64(test, press_edge_taker.drops, want_drops);
    press_edge_finish(client);
}

static void press_edge_unknown_cases_and_drop_once(ctest_t *test) {
    CHECK(test, press_edge_start());
    press_edge_taker.refuses = true;
    press_edge_check_unknown(test, 1, 0);
    press_edge_reset();
    press_edge_taker.ends = PAGESERVE_FAILED;
    press_edge_check_unknown(test, 1, 0);
    press_edge_reset();
    press_edge_taker.empty_done = true;
    press_edge_check_unknown(test, 1, 0);
    press_edge_reset();
    press_edge_taker.step_bytes = PRESS_EDGE_OVERFLOW;
    press_edge_check_unknown(test, 1, 0);
    press_edge_reset();
    press_edge_taker.steps_needed = 2;
    press_edge_taker.step_bytes = PRESS_EDGE_OVERFLOW;
    press_edge_check_unknown(test, 1, 1);
    press_edge_reset();
    press_edge_taker.steps_needed = 2;
    press_edge_taker.ends = PAGESERVE_WAITS;
    press_edge_taker.step_bytes = PRESS_EDGE_OVERFLOW;
    press_edge_check_unknown(test, 1, 1);
}

static void press_edge_passes_every_field_and_no_store(ctest_t *test) {
    static const uint8_t want_number[16] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};
    pageserve_kit_client *client;
    CHECK(test, press_edge_start());
    client = pageserve_kit_connect(press_edge_raw, press_edge_request("page01", PRESS_EDGE_TAP_BODY));
    pageserve_kit_turns(3);
    CHECK_EQ_U64(test, pageserve_kit_status(client), 200);
    CHECK(test, pageserve_kit_says(client, "\r\nContent-Type: application/json\r\n"));
    CHECK(test, pageserve_kit_says(client, "\r\nCache-Control: no-store\r\n"));
    CHECK(test, !pageserve_kit_says(client, "Access-Control-"));
    CHECK_EQ_U64(test, press_edge_taker.last.form, PRESSBODY_TAP);
    CHECK_EQ_STR(test, press_edge_taker.tap, "bar.save");
    CHECK_EQ_STR(test, press_edge_taker.thing, "tbl:1");
    CHECK_EQ_STR(test, press_edge_taker.seen, "v2");
    CHECK_EQ_MEM(test, press_edge_taker.last.number, 16, want_number, 16);
    CHECK_EQ_U64(test, press_edge_taker.last.person.standing, PAGESERVE_KNOWN);
    CHECK_EQ_I64(test, press_edge_taker.last.now_utc, PAGESERVE_KIT_NOW);
    CHECK_EQ_U64(test, press_edge_taker.last.starts, 1);
    CHECK_EQ_U64(test, press_edge_taker.last.handle.ticket, 1);
    CHECK(test, press_edge_taker.last.email.len > 0);
    press_edge_finish(client);
}

static bool press_edge_feed_pieces(pageserve_kit_client *client, size_t sent, size_t total) {
    while (sent < total) {
        size_t take = total - sent < PRESS_EDGE_CHUNK ? total - sent : PRESS_EDGE_CHUNK;
        if (!pageserve_kit_feed(client, press_edge_raw + sent, take)) return false;
        sent += take;
        pageserve_kit_wait(PRESS_EDGE_STEP_MS);
        pageserve_kit_turns(1);
    }
    pageserve_kit_turns(2);
    return true;
}

static void press_edge_check_slow_body(ctest_t *test, size_t head_len) {
    pageserve_kit_client *client = pageserve_kit_connect(press_edge_raw, head_len);
    CHECK(test, client != NULL && pageserve_kit_feed(client, press_edge_raw + head_len, PRESS_EDGE_CHUNK));
    pageserve_kit_turns(1);
    pageserve_kit_wait(PAGESERVE_BODY_MS);
    pageserve_kit_turns(1);
    CHECK(test, client->closed && pageserve_kit_status(client) == 0);
    CHECK_EQ_U64(test, press_edge_taker.begins, 0);
}

static void press_edge_full_body_in_pieces(ctest_t *test) {
    size_t head_len = press_edge_head("POST", "page01", "application/json", PAGESERVE_PRESS_BODY_MAX);
    size_t total;
    pageserve_kit_client *client;
    CHECK(test, press_edge_start());
    memset(press_edge_body, ' ', PAGESERVE_PRESS_BODY_MAX);
    press_edge_body[PAGESERVE_PRESS_BODY_MAX] = '\0';
    total = press_edge_request("page01", press_edge_body);
    client = pageserve_kit_connect(press_edge_raw, head_len);
    CHECK(test, head_len > 0 && total > head_len && client != NULL);
    pageserve_kit_turns(1);
    CHECK(test, press_edge_feed_pieces(client, head_len, total));
    CHECK_EQ_U64(test, pageserve_kit_status(client), 400);
    press_edge_finish(client);
    press_edge_check_slow_body(test, head_len);
}

CTEST_SUITE("pageserve_press_edge",
            {"refusal_status_codes", press_edge_check_status_codes},
            {"full_body_in_pieces", press_edge_full_body_in_pieces},
            {"off_is_404_for_every_method", press_edge_off_is_404_for_every_method},
            {"viewer_before_body_read", press_edge_viewer_before_body_read},
            {"unknown_before_body_read", press_edge_unknown_before_body_read},
            {"wrong_fields_count_in_rate", press_edge_wrong_fields_count_in_rate},
            {"full_places_count_in_rate", press_edge_full_places_count_in_rate},
            {"places_freed_after_body_and_bad_body", press_edge_places_freed_after_body_and_bad_body},
            {"places_freed_after_work_cut", press_edge_places_freed_after_work_cut},
            {"places_freed_after_late", press_edge_places_freed_after_late},
            {"places_freed_after_restart", press_edge_places_freed_after_restart},
            {"places_freed_after_waiting_cut", press_edge_places_freed_after_waiting_cut},
            {"unknown_cases_and_drop_once", press_edge_unknown_cases_and_drop_once},
            {"passes_every_field_and_no_store", press_edge_passes_every_field_and_no_store})
