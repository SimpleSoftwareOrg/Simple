#include <string.h>

#include "ctest/ctest.h"
#include "lib/edge/access/tests/access_door_kit.h"

enum { POST_GET_HEAD = 7, DELETE_ONLY = 16, LONG_NAME = 242 };

static const char same_page[] = "same-origin";
static const char get_line[] = "GET /mcp HTTP/1.1";
static const char head_line[] = "HEAD /mcp HTTP/1.1";
static const char delete_line[] = "DELETE /mcp HTTP/1.1";
static const char mcp_lines[] = "MCP-Protocol-Version: 1\r\nMcp-Method: ping\r\n";

static edgekit_outcome outcome;
static edgekit_outcome first;
static unsigned char first_event[EDGEKIT_EVENT_BYTES];
static char long_address[LONG_NAME + 16];

static access_door_ask page_ask(const char *token, const char *cookie) {
    return (access_door_ask){.token = token, .cookie = cookie, .origin = edgekit_origin, .site = same_page};
}

static void received_as(ctest_t *test, const access_door_ask *ask, const char *kid) {
    CHECK_EQ_U64(test, access_door_send(ask, &outcome), EDGE_RECEIVED);
    CHECK(test, access_door_is(outcome.kid, kid));
}

static void received_as_nobody(ctest_t *test, const access_door_ask *ask) {
    received_as(test, ask, "");
    CHECK_EQ_U64(test, outcome.check.present, 0);
    CHECK_EQ_U64(test, outcome.email.len, 0);
}

static void refused_with(ctest_t *test, const access_door_ask *ask, uint8_t reason, uint16_t status) {
    CHECK_EQ_U64(test, access_door_send(ask, &outcome), EDGE_REFUSED);
    CHECK_EQ_U64(test, outcome.refused.reason, reason);
    CHECK_EQ_U64(test, outcome.refused.status, status);
}

static void forbidden(ctest_t *test, const access_door_ask *ask) { refused_with(test, ask, HTTP_REFUSED_FORGED, 403); }

static void same_parts(ctest_t *test) {
    CHECK(test, core_str_eq(first.path, outcome.path));
    CHECK(test, core_str_eq(first.email, outcome.email));
    CHECK(test, core_str_eq(first.claim, outcome.claim));
    CHECK(test, core_str_eq(first.version, outcome.version));
    CHECK(test, core_str_eq(first.method, outcome.method));
    CHECK(test, core_str_eq(first.name, outcome.name));
    CHECK(test, core_str_eq(first.body, outcome.body));
}

static void same_fixed_but_times(ctest_t *test) {
    http_received left = first.received;
    http_received right = outcome.received;
    CHECK_EQ_U64(test, left.check.times, 3);
    CHECK(test, left.check.exp_utc == EDGEKIT_EXP && left.check.nbf_utc == EDGEKIT_NBF);
    CHECK_EQ_U64(test, right.check.times, 0);
    CHECK(test, right.check.exp_utc == 0 && right.check.nbf_utc == 0);
    CHECK_EQ_U64(test, right.headers, 3);
    left.check.times = 0;
    left.check.exp_utc = 0;
    left.check.nbf_utc = 0;
    left.kid_bytes = right.kid_bytes;
    CHECK(test, memcmp(&left, &right, sizeof left) == 0);
}

static void t_a_session_gives_the_same_event_as_a_token(ctest_t *test) {
    access_door_ask ask = page_ask(edgekit_token_ok, NULL);
    (void)access_door_fresh();
    ask.more = mcp_lines;
    received_as(test, &ask, edgekit_kid);
    memcpy(first_event, edgekit_event(), sizeof first_event);
    CHECK(test, edgekit_read(first_event, outcome.len, EDGE_RECEIVED, &first));
    ask.token = NULL;
    ask.cookie = access_door_cookie_ana;
    received_as(test, &ask, "door:21");
    same_parts(test);
    same_fixed_but_times(test);
}

static void answers_with_failure(ctest_t *test, const access_door_ask *ask) {
    refused_with(test, ask, HTTP_REFUSED_FRAME, 500);
    CHECK(test, !edge_access_ready(edgekit_config()));
    CHECK_EQ_U64(test, outcome.len, HTTP_REFUSED_BYTES);
    CHECK(test, edgekit_zero(edgekit_frame()->bytes, EDGEKIT_READ_BYTES));
}

static void t_log_mode_with_sessions_does_not_start(ctest_t *test) {
    access_door_ask ask = page_ask(NULL, access_door_cookie_ana);
    access_door_world *world = access_door_fresh();
    world->mode = EDGEKIT_MODE_LOG;
    answers_with_failure(test, &ask);
    ask.local = true;
    answers_with_failure(test, &ask);
    CHECK_EQ_U64(test, world->asked, 0);
    ask.local = false;
    ask.shut = true;
    received_as_nobody(test, &ask);
    CHECK(test, edge_access_ready(edgekit_config()));
}

static void not_whole(ctest_t *test, edge_door door) {
    access_door_ask ask = page_ask(NULL, access_door_cookie_ana);
    access_door_fresh()->door = door;
    answers_with_failure(test, &ask);
}

static void t_a_door_with_a_missing_function_does_not_start(ctest_t *test) {
    edge_door whole = access_door_fresh()->door;
    edge_door door = whole;
    door.sessions = NULL;
    not_whole(test, door);
    door = whole;
    door.members = NULL;
    not_whole(test, door);
    door = whole;
    door.address = NULL;
    not_whole(test, door);
    door = whole;
    door.used = NULL;
    not_whole(test, door);
    CHECK(test, !edge_access_ready(NULL));
}

static void t_a_door_without_its_own_page_does_not_start(ctest_t *test) {
    access_door_ask ask = page_ask(NULL, access_door_cookie_ana);
    edge_door whole = access_door_fresh()->door;
    edge_door door = whole;
    door.origin = (core_str_t){NULL, 0};
    not_whole(test, door);
    door.origin = (core_str_t){"", 0};
    not_whole(test, door);
    door.origin = core_str_from_cstr("https://foreign.example");
    not_whole(test, door);
    access_door_fresh()->door = whole;
    received_as(test, &ask, "door:21");
    CHECK(test, edge_access_ready(edgekit_config()));
}

static void opens_nothing(ctest_t *test, access_door_ask ask) {
    received_as_nobody(test, &ask);
    CHECK_EQ_U64(test, outcome.len, 62);
    ask.local = true;
    forbidden(test, &ask);
    CHECK_EQ_U64(test, outcome.check.present, 0);
}

static void t_a_change_needs_our_own_page(ctest_t *test) {
    access_door_ask ask = page_ask(NULL, access_door_cookie_ana);
    (void)access_door_fresh();
    ask.origin = NULL;
    opens_nothing(test, ask);
    ask.origin = access_door_second_origin;
    opens_nothing(test, ask);
    ask.origin = edgekit_origin;
    ask.site = NULL;
    opens_nothing(test, ask);
    ask.site = "cross-site";
    opens_nothing(test, ask);
    ask.site = same_page;
    ask.more = "Origin: https://app.club-team.example.net\r\n";
    opens_nothing(test, ask);
    ask.more = "sec-fetch-site: same-origin\r\n";
    opens_nothing(test, ask);
}

static void t_reading_needs_no_page(ctest_t *test) {
    access_door_ask ask = {.line = get_line, .cookie = access_door_cookie_ana};
    access_door_world *world = access_door_fresh();
    world->verbs = POST_GET_HEAD;
    received_as(test, &ask, "door:21");
    ask.line = head_line;
    received_as(test, &ask, "door:21");
    world->verbs = DELETE_ONLY;
    ask.line = delete_line;
    received_as_nobody(test, &ask);
    ask.origin = edgekit_origin;
    ask.site = same_page;
    received_as(test, &ask, "door:21");
}

static void t_two_cookie_lines_open_nothing(ctest_t *test) {
    access_door_ask ask = page_ask(NULL, access_door_cookie_ana);
    (void)access_door_fresh();
    ask.more = "cookie: __Host-door=AAECAwQFBgcICQoLDA0ODxAREhMUFRYXGBkaGxwdHh8\r\n";
    received_as_nobody(test, &ask);
    ask.more = "cookie: other=1\r\n";
    received_as_nobody(test, &ask);
}

static void t_a_session_is_over_at_its_end(ctest_t *test) {
    access_door_ask ask = page_ask(NULL, access_door_cookie_ana);
    access_door_world *world = access_door_fresh();
    world->sessions.rows[0].until_us = access_door_now_us();
    received_as_nobody(test, &ask);
    world->sessions.rows[0].until_us = access_door_now_us() + 1;
    received_as(test, &ask, "door:21");
}

static void t_other_letters_are_the_same_person(ctest_t *test) {
    access_door_ask ask = page_ask(edgekit_token_ok, access_door_cookie_ana);
    access_door_fresh()->address_ana = "ANA@Example.org";
    received_as(test, &ask, "door:21");
    CHECK(test, access_door_is(outcome.email, "ANA@Example.org"));
}

static void t_a_token_that_names_no_person_goes_with_no_session(ctest_t *test) {
    access_door_ask ask = page_ask(edgekit_token_reader, access_door_cookie_ana);
    access_door_world *world = access_door_fresh();
    forbidden(test, &ask);
    CHECK_EQ_U64(test, outcome.check.verdict, 0);
    CHECK_EQ_U64(test, outcome.check.identity, 2);
    ask.cookie = NULL;
    received_as(test, &ask, edgekit_kid);
    ask = page_ask(edgekit_token_ok, access_door_cookie_ana);
    world->now_utc = EDGEKIT_EXP + 60;
    forbidden(test, &ask);
    CHECK_EQ_U64(test, outcome.check.verdict, 14);
    ask.cookie = NULL;
    CHECK(test, access_door_same_shut(ask));
}

static void nameless(ctest_t *test, size_t address_bytes) {
    access_door_ask ask = page_ask(NULL, access_door_cookie_ana);
    access_door_fresh()->address_bytes = address_bytes;
    forbidden(test, &ask);
    ask.token = edgekit_token_ok;
    forbidden(test, &ask);
    ask.token = NULL;
    ask.local = true;
    forbidden(test, &ask);
}

static void t_an_address_that_cannot_be_opened_is_refused(ctest_t *test) {
    access_door_ask ask = page_ask(NULL, access_door_cookie_ana);
    access_door_world *world;
    memset(long_address, 0, sizeof long_address);
    memset(long_address, 'a', LONG_NAME);
    memcpy(long_address + LONG_NAME, "@example.org", sizeof "@example.org");
    nameless(test, 0);
    nameless(test, EDGE_LOCAL_EMAIL_MAX + 1);
    world = access_door_fresh();
    world->address_ana = long_address;
    world->address_bytes = EDGE_LOCAL_EMAIL_MAX;
    received_as(test, &ask, "door:21");
    CHECK(test, access_door_is(outcome.email, long_address));
}

static void unknown_key_named(ctest_t *test, const char *token, const char *with_door, const char *without) {
    access_door_ask ask = page_ask(token, NULL);
    received_as(test, &ask, with_door);
    CHECK_EQ_U64(test, outcome.check.verdict, 7);
    ask.shut = true;
    received_as(test, &ask, without);
    CHECK_EQ_U64(test, outcome.check.verdict, 7);
}

static void t_the_name_of_the_key_never_comes_from_the_request(ctest_t *test) {
    (void)access_door_fresh();
    unknown_key_named(test, "eyJhbGciOiJSUzI1NiIsImtpZCI6ImRvb3I6NyIsInR5cCI6IkpXVCJ9.e30.AAAA", "", "door:7");
    unknown_key_named(test, "eyJhbGciOiJSUzI1NiIsImtpZCI6ImxvY2FsIiwidHlwIjoiSldUIn0.e30.AAAA", "", "local");
    unknown_key_named(test, "eyJhbGciOiJSUzI1NiIsImtpZCI6ImRvb3JzIiwidHlwIjoiSldUIn0.e30.AAAA", "doors", "doors");
}

static void t_the_use_of_a_session_is_told(ctest_t *test) {
    access_door_ask ask = page_ask(NULL, access_door_cookie_ana);
    access_door_world *world = access_door_fresh();
    int64_t kept = access_door_now_us() + (SESSIONCHECK_LIFE_DAYS - 1) * access_door_day_us();
    world->sessions.rows[0].until_us = kept + 1;
    received_as(test, &ask, "door:21");
    CHECK_EQ_U64(test, world->used_calls, 0);
    world->sessions.rows[0].until_us = kept;
    received_as(test, &ask, "door:21");
    CHECK_EQ_U64(test, world->used_calls, 1);
    CHECK_EQ_U64(test, world->used_session, ACCESS_DOOR_SESSION_ANA);
}

static void t_no_known_time_no_session(ctest_t *test) {
    access_door_ask ask = page_ask(NULL, access_door_cookie_ana);
    access_door_world *world = access_door_fresh();
    world->variant = EDGEKIT_UNSYNCED;
    refused_with(test, &ask, HTTP_REFUSED_UNSYNCED, 503);
    CHECK_EQ_U64(test, world->asked, 0);
    world->variant = EDGEKIT_NORMAL;
    world->now_utc = INT64_MAX;
    received_as_nobody(test, &ask);
    world->now_utc = INT64_MIN;
    received_as_nobody(test, &ask);
}

static void t_the_largest_number_fits(ctest_t *test) {
    access_door_ask ask = page_ask(NULL, access_door_cookie_ana);
    access_door_fresh()->sessions.rows[0].session = UINT32_MAX;
    received_as(test, &ask, "door:4294967295");
}

static void t_a_foreign_origin_is_refused_beside_a_session(ctest_t *test) {
    access_door_ask ask = {.line = get_line, .cookie = access_door_cookie_ana, .origin = "https://evil.example.com"};
    access_door_fresh()->verbs = POST_GET_HEAD;
    refused_with(test, &ask, HTTP_REFUSED_ORIGIN, 403);
    CHECK(test, access_door_is(outcome.kid, "door:21"));
}

CTEST_SUITE("access_door_rules",
            {"a_session_gives_the_same_event_as_a_token", t_a_session_gives_the_same_event_as_a_token},
            {"log_mode_with_sessions_does_not_start", t_log_mode_with_sessions_does_not_start},
            {"a_door_with_a_missing_function_does_not_start", t_a_door_with_a_missing_function_does_not_start},
            {"a_door_without_its_own_page_does_not_start", t_a_door_without_its_own_page_does_not_start},
            {"a_change_needs_our_own_page", t_a_change_needs_our_own_page},
            {"reading_needs_no_page", t_reading_needs_no_page},
            {"two_cookie_lines_open_nothing", t_two_cookie_lines_open_nothing},
            {"a_session_is_over_at_its_end", t_a_session_is_over_at_its_end},
            {"other_letters_are_the_same_person", t_other_letters_are_the_same_person},
            {"a_token_that_names_no_person_goes_with_no_session", t_a_token_that_names_no_person_goes_with_no_session},
            {"an_address_that_cannot_be_opened_is_refused", t_an_address_that_cannot_be_opened_is_refused},
            {"the_name_of_the_key_never_comes_from_the_request", t_the_name_of_the_key_never_comes_from_the_request},
            {"the_use_of_a_session_is_told", t_the_use_of_a_session_is_told},
            {"no_known_time_no_session", t_no_known_time_no_session},
            {"the_largest_number_fits", t_the_largest_number_fits},
            {"a_foreign_origin_is_refused_beside_a_session", t_a_foreign_origin_is_refused_beside_a_session})
