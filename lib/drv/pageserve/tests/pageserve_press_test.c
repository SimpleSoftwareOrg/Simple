#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/pageserve/tests/pageserve_kit.h"
#include "lib/sim/hostsim/hostsim.h"

enum { PRESS_TEST_RAW = 4096, PRESS_TEST_DAY_MS = 86400000 };

typedef struct press_taker {
    uint32_t begins;
    uint32_t steps;
    uint32_t drops;
    uint32_t steps_needed;
    pageserve_step ends;
    bool refuses;
    size_t step_bytes;
    pageserve_press last;
    char order[64];
    uint32_t order_len;
    char email[EDGETOKEN_EMAIL_BYTES + 1];
    char tap[PRESSBODY_TAP_MAX + 1];
} press_taker;

static press_taker taker;
static core_str_t viewer_client;
static char raw_request[PRESS_TEST_RAW];
static char expected_wire[4096];

static const char PRESS_OK_BODY[] = "{\"yes\":\"00112233445566778899aabbccddeeff\"}";
static const char PRESS_ANSWER[] = "{\"outcome\":\"done\"}";
static const char PRESS_UNKNOWN[] = "{\"outcome\":\"unknown\"}";
static const char PRESS_SHIELD[] =
    "Referrer-Policy: no-referrer\r\n"
    "X-Content-Type-Options: nosniff\r\n"
    "Cross-Origin-Resource-Policy: same-origin\r\n"
    "Cross-Origin-Opener-Policy: same-origin\r\n"
    "Strict-Transport-Security: max-age=31536000\r\n"
    "Permissions-Policy: camera=(), microphone=(), geolocation=()\r\n"
    "Connection: close\r\n\r\n";

static bool press_test_begin(void *context, const pageserve_press *press) {
    press_taker *state = context;
    state->begins++;
    state->last = *press;
    memset(state->email, 0, sizeof state->email);
    memset(state->tap, 0, sizeof state->tap);
    if (press->email.len < sizeof state->email && press->email.len > 0) memcpy(state->email, press->email.ptr, press->email.len);
    if (press->tap.len < sizeof state->tap && press->tap.len > 0) memcpy(state->tap, press->tap.ptr, press->tap.len);
    return !state->refuses;
}

static pageserve_step press_test_step(void *context, const pageserve_press_handle *handle, pageserve_press_answer *answer) {
    press_taker *state = context;
    answer->handle = *handle;
    state->steps++;
    if (state->order_len + 1u < sizeof state->order) {
        state->order[state->order_len] = 'P';
        state->order_len++;
    }
    for (size_t index = 0; index < state->step_bytes; index++) core_buf_put_char(answer->text, 'z');
    if (state->steps < state->steps_needed) return PAGESERVE_MORE;
    if (state->step_bytes == 0 && state->ends == PAGESERVE_DONE) core_buf_put_str(answer->text, core_str_from_cstr(PRESS_ANSWER));
    return state->ends;
}

static void press_test_drop(void *context, const pageserve_press_handle *handle) {
    press_taker *state = context;
    (void)handle;
    state->drops++;
}

static const pageserve_presses_ops press_test_ops = {.begin = press_test_begin, .step = press_test_step, .drop = press_test_drop};
static pageserve_presses press_test_port(void) { return (pageserve_presses){.context = &taker, .ops = &press_test_ops}; }

static void press_test_reset(void) {
    memset(&taker, 0, sizeof taker);
    taker.steps_needed = 1;
    taker.ends = PAGESERVE_DONE;
}

static bool press_test_start(void) {
    press_test_reset();
    if (!pageserve_kit_start()) return false;
    pageserve_kit_driver.config.presses = press_test_port();
    return true;
}

static size_t press_test_build(const char *method, const char *target, const char *headers, const char *body) {
    size_t body_len = body == NULL ? 0 : strlen(body);
    int32_t head_len = snprintf(raw_request, sizeof raw_request, "%s %s HTTP/1.1\r\n%s\r\n", method, target, headers);
    if (head_len <= 0 || (size_t)head_len + body_len >= sizeof raw_request) return 0;
    if (body_len > 0) memcpy(raw_request + (size_t)head_len, body, body_len);
    return (size_t)head_len + body_len;
}

static size_t press_test_valid_req(const char *token_name, const char *body) {
    static char headers[2400];
    int32_t written = snprintf(headers, sizeof headers,
                               "Host: pages.example.org\r\nOrigin: https://pages.example.org\r\n"
                               "Sec-Fetch-Site: same-origin\r\nCf-Access-Jwt-Assertion: %s\r\n"
                               "Content-Type: application/json\r\nContent-Length: %zu\r\n",
                               pageserve_kit_token(token_name), strlen(body));
    if (written <= 0 || (size_t)written >= sizeof headers) return 0;
    return press_test_build("POST", "/press", headers, body);
}

static uint32_t press_test_send_raw(size_t len, uint32_t turns) {
    pageserve_kit_client *client = pageserve_kit_connect(raw_request, len);
    uint32_t status;
    if (client == NULL) return 0;
    pageserve_kit_turns(turns);
    status = pageserve_kit_status(client);
    client->gone = true;
    pageserve_kit_turns(1);
    pageserve_kit_net_forget();
    return status;
}

static size_t press_test_wire(const char *line, const char *type, const char *cache, const char *body) {
    size_t body_len = strlen(body);
    core_str_t policy = pageserve_policy();
    int32_t written = snprintf(expected_wire, sizeof expected_wire,
                               "%sContent-Type: %s\r\nContent-Length: %zu\r\nContent-Security-Policy: %.*s\r\n%s%s%s",
                               line, type, body_len, (int)policy.len, policy.ptr, cache, PRESS_SHIELD, body);
    return written > 0 && (size_t)written < sizeof expected_wire ? (size_t)written : 0;
}

typedef struct press_expect {
    const char *line;
    const char *type;
    const char *body;
} press_expect;

static void press_test_check_off(ctest_t *test, const pageserve_kit_ask *ask, const press_expect *want) {
    const char *cache = strcmp(want->line, "HTTP/1.1 200 OK\r\n") == 0 && strcmp(want->type, "text/javascript; charset=utf-8") == 0
                            ? "Cache-Control: private, max-age=31536000, immutable\r\nCross-Origin-Embedder-Policy: require-corp\r\n"
                            : "Cache-Control: no-store\r\n";
    size_t want_len = press_test_wire(want->line, want->type, cache, want->body);
    pageserve_kit_client *client = pageserve_kit_send(ask);
    pageserve_kit_turns(3);
    CHECK(test, client != NULL && want_len > 0);
    CHECK_EQ_MEM(test, client->output, client->out_len, expected_wire, want_len);
    client->gone = true;
    pageserve_kit_turns(1);
    pageserve_kit_net_forget();
}

static void press_test_off_batch_one(ctest_t *test) {
    static const char *const nf_paths[] = {"/press", "/press?x", "/press?a=1", "/text", "/receipt", "/pic-ok", "/ui/x", "/cdn-cgi/x",
                                           "/pic/x", "/app/missing"};
    static const press_expect not_found = {"HTTP/1.1 404 Not Found\r\n", "application/json", "{}"};
    pageserve_kit_ask ask;
    for (size_t index = 0; index < sizeof nf_paths / sizeof nf_paths[0]; index++) {
        ask = pageserve_kit_get(nf_paths[index]);
        press_test_check_off(test, &ask, &not_found);
        ask.method = "POST";
        ask.origin = pageserve_kit_origin;
        press_test_check_off(test, &ask, &not_found);
    }
}

static void press_test_off_batch_two(ctest_t *test) {
    static const char *const methods[] = {"HEAD", "POST", "PUT"};
    static const char *const bad_extra[] = {"Content-Length: 2\r\n", "Transfer-Encoding: chunked\r\n", "Expect: 100-continue\r\n",
                                            "Content-Length: 1\r\nContent-Length: 2\r\n"};
    static const press_expect forbidden = {"HTTP/1.1 403 Forbidden\r\n", "application/json", "{}"};
    static const press_expect method = {"HTTP/1.1 405 Method Not Allowed\r\nAllow: GET\r\n", "application/json", "{}"};
    static const press_expect not_found = {"HTTP/1.1 404 Not Found\r\n", "application/json", "{}"};
    static const press_expect bad_req = {"HTTP/1.1 400 Bad Request\r\n", "application/json", "{}"};
    pageserve_kit_ask ask;
    for (size_t index = 0; index < sizeof methods / sizeof methods[0]; index++) {
        ask = pageserve_kit_get("/");
        ask.method = methods[index];
        press_test_check_off(test, &ask, &forbidden);
        ask.origin = pageserve_kit_origin;
        press_test_check_off(test, &ask, &method);
        ask.target = "/press";
        press_test_check_off(test, &ask, &not_found);
    }
    for (size_t index = 0; index < sizeof bad_extra / sizeof bad_extra[0]; index++) {
        ask = pageserve_kit_get("/look?at=/&wide=412&line=38");
        ask.extra = bad_extra[index];
        press_test_check_off(test, &ask, &bad_req);
    }
}

static const press_expect PRESS_OFF_SHELL = {"HTTP/1.1 200 OK\r\n", "text/html; charset=utf-8",
                                             "<!doctype html><title>Club</title><link rel=stylesheet href=/app/bfd2632829b8/club.css>"
                                             "<script type=module src=/app/bfd2632829b8/club.js></script>"};
static const press_expect PRESS_OFF_SIGNED_IN = {"HTTP/1.1 200 OK\r\n", "text/html; charset=utf-8",
                                                 "<!doctype html>\n<html lang=\"en\">\n<meta charset=\"utf-8\">\n"
                                                 "<meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">\n"
                                                 "<title>Signed in</title>\n<p>You are signed in. Go back to the other page.</p>\n</html>\n"};
static const press_expect PRESS_OFF_SCRIPT = {"HTTP/1.1 200 OK\r\n", "text/javascript; charset=utf-8", "export const club = 1;"};
static const press_expect PRESS_OFF_LOOK = {"HTTP/1.1 200 OK\r\n", "text/plain; charset=utf-8", "{\"at\":\"/\"}\n"};
static const press_expect PRESS_OFF_UNAUTH = {"HTTP/1.1 401 Unauthorized\r\n", "application/json", "{}"};
static const press_expect PRESS_OFF_FORBIDDEN = {"HTTP/1.1 403 Forbidden\r\n", "application/json", "{}"};

static void pageserve_off_is_today(ctest_t *test) {
    pageserve_kit_ask ask;
    CHECK(test, pageserve_kit_start());
    press_test_off_batch_one(test);
    press_test_off_batch_two(test);
    ask = pageserve_kit_get("/");
    press_test_check_off(test, &ask, &PRESS_OFF_SHELL);
    ask.target = "/app/in";
    press_test_check_off(test, &ask, &PRESS_OFF_SIGNED_IN);
    ask.target = "/app/bfd2632829b8/club.js";
    press_test_check_off(test, &ask, &PRESS_OFF_SCRIPT);
    ask.target = "/look?at=/&wide=412&line=38";
    press_test_check_off(test, &ask, &PRESS_OFF_LOOK);
    ask.token = NULL;
    press_test_check_off(test, &ask, &PRESS_OFF_UNAUTH);
    ask = pageserve_kit_get("/press");
    ask.token = NULL;
    press_test_check_off(test, &ask, &PRESS_OFF_UNAUTH);
    ask = pageserve_kit_get("/press");
    ask.host = "other.example.org";
    press_test_check_off(test, &ask, &PRESS_OFF_FORBIDDEN);
}

static void press_test_init_partial(ctest_t *test) {
    static const pageserve_presses_ops only_begin = {.begin = press_test_begin};
    static const pageserve_presses_ops begin_and_step = {.begin = press_test_begin, .step = press_test_step};
    static pageserve spare;
    static pageserve_config config;
    config = pageserve_kit_config();
    CHECK(test, pageserve_kit_start());
    config.presses.context = &taker;
    CHECK(test, !pageserve_init(&spare, &config));
    config = pageserve_kit_config();
    config.presses.ops = &only_begin;
    CHECK(test, !pageserve_init(&spare, &config));
    config.presses.ops = &begin_and_step;
    CHECK(test, !pageserve_init(&spare, &config));
    config.presses.ops = &press_test_ops;
    CHECK(test, pageserve_init(&spare, &config));
}

static void press_test_foreign_one(ctest_t *test, const char *method, const char *target, const char *headers) {
    size_t len = press_test_build(method, target, headers, PRESS_OK_BODY);
    pageserve_kit_client *client = pageserve_kit_connect(raw_request, len);
    CHECK(test, len > 0 && client != NULL);
    pageserve_kit_turns(3);
    CHECK(test, pageserve_kit_status(client) >= 400);
    CHECK(test, pageserve_kit_body_is(client, "{}"));
    CHECK(test, !pageserve_kit_says(client, "Access-Control-"));
    client->gone = true;
    pageserve_kit_turns(1);
    pageserve_kit_net_forget();
}

static const char *const PRESS_FOREIGN_HDRS[] = {
    "Host: pages.example.org\r\nSec-Fetch-Site: same-origin\r\nContent-Type: application/json\r\nContent-Length: 42\r\n",
    "Host: pages.example.org\r\nOrigin: https://pages.example.org\r\nOrigin: https://pages.example.org\r\n"
    "Sec-Fetch-Site: same-origin\r\nContent-Type: application/json\r\nContent-Length: 42\r\n",
    "Host: pages.example.org\r\nOrigin: null\r\nSec-Fetch-Site: same-origin\r\nContent-Type: application/json\r\nContent-Length: 42\r\n",
    "Host: pages.example.org\r\nOrigin: https://sub.pages.example.org\r\nSec-Fetch-Site: same-origin\r\n"
    "Content-Type: application/json\r\nContent-Length: 42\r\n",
    "Host: pages.example.org\r\nOrigin: https://pages.example.org:8443\r\nSec-Fetch-Site: same-origin\r\n"
    "Content-Type: application/json\r\nContent-Length: 42\r\n",
    "Host: pages.example.org\r\nOrigin: https://pages.example.org\r\nSec-Fetch-Site: same-site\r\n"
    "Content-Type: application/json\r\nContent-Length: 42\r\n",
    "Host: pages.example.org\r\nOrigin: https://pages.example.org\r\nSec-Fetch-Site: same-origin\r\n"
    "Sec-Fetch-Site: same-origin\r\nContent-Type: application/json\r\nContent-Length: 42\r\n",
    "Host: pages.example.org\r\nOrigin: https://pages.example.org\r\nContent-Type: application/json\r\nContent-Length: 42\r\n",
    "Host: pages.example.org\r\nOrigin: https://pages.example.org\r\nSec-Fetch-Site: same-origin\r\n"
    "Content-Type: text/plain\r\nContent-Length: 42\r\n",
    "Host: pages.example.org\r\nOrigin: https://pages.example.org\r\nSec-Fetch-Site: same-origin\r\n"
    "Content-Type: application/json; charset=utf-8\r\nContent-Length: 42\r\n",
    "Host: pages.example.org\r\nOrigin: https://pages.example.org\r\nSec-Fetch-Site: same-origin\r\n"
    "Content-Type: application/json\r\nContent-Type: application/json\r\nContent-Length: 42\r\n",
    "Host: pages.example.org\r\nOrigin: https://pages.example.org\r\nSec-Fetch-Site: same-origin\r\n"
    "Content-Type: application/json\r\nContent-Length: 0\r\n",
    "Host: pages.example.org\r\nOrigin: https://pages.example.org\r\nSec-Fetch-Site: same-origin\r\n"
    "Content-Type: application/json\r\nContent-Length: 16897\r\n",
    "Host: pages.example.org\r\nOrigin: https://pages.example.org\r\nSec-Fetch-Site: same-origin\r\n"
    "Content-Type: application/json\r\nContent-Length: 42\r\nTransfer-Encoding: chunked\r\n",
    "Host: pages.example.org\r\nOrigin: https://pages.example.org\r\nSec-Fetch-Site: same-origin\r\n"
    "Content-Type: application/json\r\nContent-Length: 42\r\nExpect: 100-continue\r\n",
    "Host: other.example.org\r\nOrigin: https://pages.example.org\r\nSec-Fetch-Site: same-origin\r\n"
    "Content-Type: application/json\r\nContent-Length: 42\r\n"};

static void press_test_foreign_variants(ctest_t *test, const char *token) {
    static char hdr[2400];
    for (size_t index = 0; index < sizeof PRESS_FOREIGN_HDRS / sizeof PRESS_FOREIGN_HDRS[0]; index++) {
        (void)snprintf(hdr, sizeof hdr, "%sCf-Access-Jwt-Assertion: %s\r\n", PRESS_FOREIGN_HDRS[index], token);
        press_test_foreign_one(test, "POST", "/press", hdr);
    }
}

static void pageserve_a_foreign_press_changes_nothing(ctest_t *test) {
    static char good[2400];
    const char *token;
    CHECK(test, press_test_start());
    token = pageserve_kit_token("page01");
    (void)snprintf(good, sizeof good,
                   "Host: pages.example.org\r\nOrigin: https://pages.example.org\r\nSec-Fetch-Site: same-origin\r\n"
                   "Cf-Access-Jwt-Assertion: %s\r\nContent-Type: APPLICATION/JSON\r\nContent-Length: 42\r\n",
                   token);
    press_test_foreign_variants(test, token);
    press_test_foreign_one(test, "GET", "/press", good);
    press_test_foreign_one(test, "HEAD", "/press", good);
    press_test_foreign_one(test, "PUT", "/press", good);
    press_test_foreign_one(test, "POST", "/press?x=1", good);
    press_test_foreign_one(test, "POST", "/press/", good);
    CHECK_EQ_U64(test, taker.begins, 0);
    CHECK_EQ_U64(test, press_test_send_raw(press_test_build("POST", "/press", good, PRESS_OK_BODY), 3), 200);
    CHECK_EQ_U64(test, taker.begins, 1);
    CHECK_EQ_U64(test, taker.last.form, PRESSBODY_YES);
}

static void pageserve_the_viewer_never_presses(ctest_t *test) {
    size_t len;
    pageserve_kit_client *client;
    CHECK(test, press_test_start());
    pageserve_kit_driver.config.signin.site.token.audience = hostsim_setting("audience");
    viewer_client = hostsim_setting("reader_client_id");
    pageserve_kit_driver.config.signin.site.viewer = &viewer_client;
    len = press_test_valid_req("service_reader", PRESS_OK_BODY);
    client = pageserve_kit_connect(raw_request, len);
    pageserve_kit_turns(3);
    CHECK_EQ_U64(test, pageserve_kit_status(client), 403);
    CHECK_EQ_U64(test, taker.begins, 0);
    CHECK_EQ_U64(test, pageserve_kit_asked.persons, 0);
}

static void pageserve_a_person_not_known_is_refused_at_once(ctest_t *test) {
    static const uint8_t standings[] = {PAGESERVE_NOBODY, PAGESERVE_LEFT, PAGESERVE_PAUSED};
    CHECK(test, press_test_start());
    for (size_t index = 0; index < sizeof standings; index++) {
        pageserve_kit_asked.person.standing = standings[index];
        CHECK_EQ_U64(test, press_test_send_raw(press_test_valid_req("page01", PRESS_OK_BODY), 3), 403);
    }
    CHECK_EQ_U64(test, taker.begins, 0);
}

static void pageserve_refused_presses_count(ctest_t *test) {
    static const char bad[] = "{\"bad\":1}";
    CHECK(test, press_test_start());
    for (uint32_t round = 0; round < 90; round++) {
        CHECK_EQ_U64(test, press_test_send_raw(press_test_valid_req("page01", bad), 3), 400);
    }
    CHECK_EQ_U64(test, press_test_send_raw(press_test_valid_req("page01", PRESS_OK_BODY), 3), 429);
    CHECK_EQ_U64(test, press_test_send_raw(press_test_valid_req("page02", PRESS_OK_BODY), 3), 200);
    CHECK_EQ_U64(test, pageserve_kit_told_target("/look?at=/&wide=412&line=38"), 200);
    CHECK_EQ_U64(test, taker.begins, 1);
}

static void pageserve_two_presses_and_six_looks(ctest_t *test) {
    pageserve_kit_client *first;
    pageserve_kit_client *second;
    pageserve_kit_client *third;
    pageserve_kit_client *looks[6];
    size_t len;
    CHECK(test, press_test_start());
    len = press_test_valid_req("page01", PRESS_OK_BODY);
    first = pageserve_kit_connect(raw_request, len - 5u);
    second = pageserve_kit_connect(raw_request, press_test_valid_req("page02", PRESS_OK_BODY) - 5u);
    pageserve_kit_turns(2);
    third = pageserve_kit_connect(raw_request, press_test_valid_req("page03", PRESS_OK_BODY));
    pageserve_kit_turns(2);
    CHECK_EQ_U64(test, pageserve_kit_status(third), 503);
    CHECK(test, pageserve_kit_says(third, "\r\nRetry-After: 1\r\n") && pageserve_kit_says(third, "Look at the page"));
    CHECK(test, !pageserve_kit_says(third, "changed"));
    third->gone = true;
    pageserve_kit_turns(1);
    pageserve_kit_net_forget();
    for (uint32_t index = 0; index < 6; index++) looks[index] = pageserve_kit_look("/");
    pageserve_kit_turns(12);
    for (uint32_t index = 0; index < 6; index++) CHECK_EQ_U64(test, pageserve_kit_status(looks[index]), 200);
    pageserve_kit_wait(5000);
    pageserve_kit_turns(2);
    CHECK(test, first->closed && second->closed);
    CHECK_EQ_U64(test, taker.begins, 0);
    CHECK_EQ_U64(test, press_test_send_raw(press_test_valid_req("page01", PRESS_OK_BODY), 3), 200);
    CHECK_EQ_U64(test, taker.begins, 1);
}

static void press_test_split_one(ctest_t *test, const char *saved, size_t total, size_t split) {
    pageserve_kit_client *client;
    if (split % 80u == 0) pageserve_kit_wait(61000);
    client = pageserve_kit_connect(saved, split);
    pageserve_kit_turns(1);
    CHECK(test, pageserve_kit_feed(client, saved + split, total - split));
    pageserve_kit_turns(3);
    CHECK_EQ_U64(test, pageserve_kit_status(client), 200);
    CHECK(test, pageserve_kit_body_is(client, PRESS_ANSWER));
    client->gone = true;
    pageserve_kit_turns(1);
    pageserve_kit_net_forget();
}

static void pageserve_a_body_in_any_pieces(ctest_t *test) {
    static char saved[PRESS_TEST_RAW];
    size_t total;
    pageserve_kit_client *client;
    CHECK(test, press_test_start());
    total = press_test_valid_req("page01", PRESS_OK_BODY);
    memcpy(saved, raw_request, total);
    client = pageserve_kit_connect(saved, 1);
    for (size_t pos = 1; pos < total; pos++) {
        pageserve_kit_turns(1);
        CHECK(test, pageserve_kit_feed(client, saved + pos, 1));
    }
    pageserve_kit_turns(3);
    CHECK_EQ_U64(test, pageserve_kit_status(client), 200);
    CHECK(test, pageserve_kit_body_is(client, PRESS_ANSWER));
    client->gone = true;
    pageserve_kit_turns(1);
    pageserve_kit_net_forget();
    for (size_t split = 1; split < total; split++) press_test_split_one(test, saved, total, split);
}

static void pageserve_no_answer_is_unknown(ctest_t *test) {
    pageserve_kit_client *client;
    CHECK(test, press_test_start());
    taker.ends = PAGESERVE_FAILED;
    client = pageserve_kit_connect(raw_request, press_test_valid_req("page01", PRESS_OK_BODY));
    pageserve_kit_turns(3);
    CHECK_EQ_U64(test, pageserve_kit_status(client), 200);
    CHECK(test, pageserve_kit_body_is(client, PRESS_UNKNOWN));
    CHECK_EQ_U64(test, taker.drops, 0);
    press_test_reset();
    taker.steps_needed = 5;
    client = pageserve_kit_connect(raw_request, press_test_valid_req("page01", PRESS_OK_BODY));
    pageserve_kit_turns(1);
    pageserve_kit_wait(5000);
    pageserve_kit_turns(2);
    CHECK_EQ_U64(test, pageserve_kit_status(client), 200);
    CHECK(test, pageserve_kit_body_is(client, PRESS_UNKNOWN));
    CHECK_EQ_U64(test, taker.begins, 1);
    CHECK_EQ_U64(test, taker.drops, 1);
    press_test_reset();
    taker.steps_needed = 5;
    client = pageserve_kit_connect(raw_request, press_test_valid_req("page01", PRESS_OK_BODY));
    pageserve_kit_turns(1);
    client->gone = true;
    pageserve_kit_turns(2);
    CHECK_EQ_U64(test, taker.begins, 1);
    CHECK_EQ_U64(test, taker.drops, 1);
}

static void pageserve_presses_and_looks_take_turns(ctest_t *test) {
    pageserve_kit_client *look_one;
    pageserve_kit_client *look_two;
    pageserve_kit_client *press_one;
    size_t len;
    CHECK(test, press_test_start());
    pageserve_kit_asked.steps_needed = 4;
    taker.steps_needed = 2;
    look_one = pageserve_kit_look("/a");
    look_two = pageserve_kit_look("/b");
    len = press_test_valid_req("page01", PRESS_OK_BODY);
    press_one = pageserve_kit_connect(raw_request, len);
    pageserve_kit_turns(3);
    CHECK(test, look_one != NULL && look_two != NULL && press_one != NULL);
    CHECK(test, taker.steps >= 1);
    pageserve_kit_turns(10);
    CHECK_EQ_U64(test, pageserve_kit_status(press_one), 200);
}

static void pageserve_extra_body_bytes_are_400(ctest_t *test) {
    size_t len;
    CHECK(test, press_test_start());
    len = press_test_valid_req("page01", PRESS_OK_BODY);
    raw_request[len] = 'x';
    len++;
    CHECK_EQ_U64(test, press_test_send_raw(len, 3), 400);
    CHECK_EQ_U64(test, taker.begins, 0);
}

static void pageserve_night_counts_presses_without_leaks(ctest_t *test) {
    CHECK(test, press_test_start());
    CHECK_EQ_U64(test, press_test_send_raw(press_test_valid_req("page01", PRESS_OK_BODY), 3), 200);
    CHECK_EQ_U64(test, press_test_send_raw(press_test_valid_req("page01", PRESS_OK_BODY), 3), 200);
    pageserve_kit_wait(PRESS_TEST_DAY_MS);
    CHECK_EQ_U64(test, pageserve_kit_told_target("/"), 200);
    CHECK(test, strstr(pageserve_kit_lines(), "presses 2\n") != NULL);
    CHECK(test, strstr(pageserve_kit_lines(), "0011223344") == NULL);
    CHECK(test, strstr(pageserve_kit_lines(), "caller01") == NULL);
}

CTEST_SUITE("pageserve_press",
            {"off_is_today", pageserve_off_is_today},
            {"init_rejects_partial_presses", press_test_init_partial},
            {"a_foreign_press_changes_nothing", pageserve_a_foreign_press_changes_nothing},
            {"the_viewer_never_presses", pageserve_the_viewer_never_presses},
            {"a_person_not_known_is_refused_at_once", pageserve_a_person_not_known_is_refused_at_once},
            {"refused_presses_count", pageserve_refused_presses_count},
            {"two_presses_and_six_looks", pageserve_two_presses_and_six_looks},
            {"a_body_in_any_pieces", pageserve_a_body_in_any_pieces},
            {"no_answer_is_unknown", pageserve_no_answer_is_unknown},
            {"presses_and_looks_take_turns", pageserve_presses_and_looks_take_turns},
            {"extra_body_bytes_are_400", pageserve_extra_body_bytes_are_400},
            {"night_counts_presses_without_leaks", pageserve_night_counts_presses_without_leaks})
