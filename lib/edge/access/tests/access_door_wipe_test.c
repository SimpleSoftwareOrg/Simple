#include <string.h>

#include "ctest/ctest.h"
#include "lib/edge/access/tests/access_door_kit.h"

enum { CASES = 2048, NOTE_AT = 9, ENFORCED = 862 };

static const char noted_body[] = "{\"note\":\"AAECAwQFBgcICQoLDA0ODxAREhMUFRYXGBkaGxwdHh8\"}";
static const char get_junk_line[] = "POST /mcp?__Host-door=xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx HTTP/1.1";
static const char secret_path_line[] = "POST /AAECAwQFBgcICQoLDA0ODxAREhMUFRYXGBkaGxwdHh8 HTTP/1.1";
static const char junk_then_secret_line[] =
    "POST /AAECAwQFBgcICQoLDA0ODxAREhMUFRYXGBkaGxwdHh8?__Host-door=xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx HTTP/1.1";
static const char named_line[] = "Mcp-Name: AAECAwQFBgcICQoLDA0ODxAREhMUFRYXGBkaGxwdHh8\r\n";

static edgekit_outcome outcome;
static edgekit_case cases[CASES];
static unsigned char before[EDGEKIT_EVENT_BYTES];

static access_door_ask noted_ask(void) {
    return (access_door_ask){.cookie = access_door_cookie_ana, .origin = edgekit_origin, .site = "same-origin",
                             .body = noted_body};
}

static void sent(ctest_t *test, const access_door_ask *ask, edge_rc wanted) {
    CHECK_EQ_U64(test, access_door_send(ask, &outcome), wanted);
    CHECK(test, edgekit_valid(&outcome));
    CHECK(test, edgekit_zero(edgekit_frame()->bytes, EDGEKIT_READ_BYTES));
    CHECK(test, edgekit_zero(edgekit_event() + outcome.len, EDGEKIT_EVENT_BYTES - outcome.len));
    CHECK(test, !edgekit_contains(edgekit_event(), EDGEKIT_EVENT_BYTES, core_str_from_cstr(access_door_ana)));
    CHECK(test, !edgekit_contains(edgekit_event(), EDGEKIT_EVENT_BYTES, core_str_from_cstr("sealed-ana")));
    if (ask->token != NULL) {
        CHECK(test, !edgekit_contains(edgekit_event(), EDGEKIT_EVENT_BYTES, core_str_from_cstr(ask->token)));
    }
}

static void refused(ctest_t *test, const access_door_ask *ask, uint8_t reason, uint16_t status) {
    sent(test, ask, EDGE_REFUSED);
    CHECK_EQ_U64(test, outcome.refused.reason, reason);
    CHECK_EQ_U64(test, outcome.refused.status, status);
    CHECK_EQ_U64(test, outcome.email.len, 0);
}

static bool note_emptied(core_str_t body) {
    static unsigned char wanted[sizeof noted_body];
    memcpy(wanted, noted_body, sizeof noted_body);
    memset(wanted + NOTE_AT, 0, SESSIONCHECK_TOKEN_SIGNS);
    return body.len == sizeof noted_body - 1u && memcmp(body.ptr, wanted, body.len) == 0;
}

static void t_the_cookie_is_in_no_event(ctest_t *test) {
    access_door_ask ask = noted_ask();
    (void)access_door_fresh();
    sent(test, &ask, EDGE_RECEIVED);
    CHECK(test, access_door_is(outcome.kid, "door:21"));
    CHECK(test, note_emptied(outcome.body));
}

static void t_a_copy_is_wiped_also_behind_another_value(ctest_t *test) {
    access_door_ask ask = noted_ask();
    (void)access_door_fresh();
    ask.line = get_junk_line;
    sent(test, &ask, EDGE_RECEIVED);
    CHECK(test, access_door_is(outcome.kid, "door:21"));
    CHECK(test, note_emptied(outcome.body));
    ask.line = junk_then_secret_line;
    refused(test, &ask, HTTP_REFUSED_ENDPOINT, 0);
    ask.line = get_junk_line;
    ask.cookie = "one=1; x__Host-door=xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx;\t__Host-door=AAECAwQFBgcICQoLDA0ODxAREhMUFRYXGBkaGxwdHh8; two=2";
    sent(test, &ask, EDGE_RECEIVED);
    CHECK(test, access_door_is(outcome.kid, "door:21"));
    CHECK(test, note_emptied(outcome.body));
}

static void t_two_copies_are_wiped(ctest_t *test) {
    static const char body[] = "{\"notes\":[\"AAECAwQFBgcICQoLDA0ODxAREhMUFRYXGBkaGxwdHh8\",\"AAECAwQFBgcICQoLDA0ODxAREhMUFRYXGBkaGxwdHh8\"]}";
    access_door_ask ask = noted_ask();
    (void)access_door_fresh();
    ask.line = get_junk_line;
    ask.body = body;
    sent(test, &ask, EDGE_RECEIVED);
    CHECK_EQ_U64(test, outcome.body.len, sizeof body - 1u);
}

static void t_the_cookie_is_wiped_when_nobody_is_let_in(ctest_t *test) {
    access_door_ask ask = noted_ask();
    access_door_world *world = access_door_fresh();
    world->sessions.rows[0].until_us = access_door_now_us();
    sent(test, &ask, EDGE_RECEIVED);
    CHECK_EQ_U64(test, outcome.check.present, 0);
    CHECK(test, note_emptied(outcome.body));
    ask.local = true;
    refused(test, &ask, HTTP_REFUSED_FORGED, 403);
}

static void t_the_cookie_is_wiped_in_every_refusal(ctest_t *test) {
    access_door_ask ask = noted_ask();
    access_door_world *world = access_door_fresh();
    ask.token = edgekit_token_text(EDGEKIT_PERSON_BAD).ptr;
    refused(test, &ask, HTTP_REFUSED_FORGED, 403);
    ask.token = edgekit_token_ok;
    world->address_ana = "eva@example.org";
    refused(test, &ask, HTTP_REFUSED_FORGED, 403);
    CHECK(test, !edgekit_contains(edgekit_event(), EDGEKIT_EVENT_BYTES, core_str_from_cstr("eva@")));
    ask.token = NULL;
    ask.origin = "https://evil.example.com";
    refused(test, &ask, HTTP_REFUSED_ORIGIN, 403);
    world->variant = EDGEKIT_UNSYNCED;
    refused(test, &ask, HTTP_REFUSED_UNSYNCED, 503);
    world->variant = EDGEKIT_NORMAL;
    ask.more = "Content-Length: 1\r\n";
    refused(test, &ask, HTTP_REFUSED_FRAME, 400);
}

static void t_the_cookie_is_wiped_in_a_stored_header(ctest_t *test) {
    access_door_ask ask = noted_ask();
    (void)access_door_fresh();
    ask.more = named_line;
    sent(test, &ask, EDGE_RECEIVED);
    CHECK_EQ_U64(test, outcome.name.len, SESSIONCHECK_TOKEN_SIGNS);
    CHECK(test, edgekit_zero((const unsigned char *)outcome.name.ptr, outcome.name.len));
}

static void t_a_cookie_that_opens_nothing_is_wiped_too(ctest_t *test) {
    access_door_ask ask = noted_ask();
    (void)access_door_fresh();
    ask.cookie = "other=1";
    ask.more = "Cookie: __Host-door=AAECAwQFBgcICQoLDA0ODxAREhMUFRYXGBkaGxwdHh8\r\n";
    sent(test, &ask, EDGE_RECEIVED);
    CHECK_EQ_U64(test, outcome.check.present, 0);
    CHECK(test, note_emptied(outcome.body));
    ask.more = "Mcp-Name: __Host-door=short\r\n";
    ask.body = NULL;
    sent(test, &ask, EDGE_RECEIVED);
    CHECK(test, !edgekit_contains(edgekit_event(), EDGEKIT_EVENT_BYTES, core_str_from_cstr("short")));
}

static void t_the_cookie_is_not_in_a_refused_path(ctest_t *test) {
    access_door_ask ask = noted_ask();
    (void)access_door_fresh();
    ask.line = secret_path_line;
    refused(test, &ask, HTTP_REFUSED_ENDPOINT, 0);
    CHECK_EQ_U64(test, outcome.len, 99);
    CHECK_EQ_U64(test, outcome.path.len, SESSIONCHECK_TOKEN_SIGNS + 1);
    CHECK(test, edgekit_zero((const unsigned char *)outcome.path.ptr + 1, SESSIONCHECK_TOKEN_SIGNS));
}

static void t_an_unfinished_request_stays_as_it_is(ctest_t *test) {
    access_door_ask ask = noted_ask();
    access_door_world *world = access_door_fresh();
    world->cut = 5;
    CHECK_EQ_U64(test, access_door_send(&ask, &outcome), EDGE_NEED_MORE);
    CHECK_EQ_U64(test, outcome.len, 0);
    CHECK_EQ_U64(test, world->asked, 0);
    CHECK(test, access_door_frame_as_sent());
    CHECK(test, edgekit_zero(edgekit_event(), EDGEKIT_EVENT_BYTES));
}

static bool door_changes_no_byte(const edgekit_case *item) {
    edge_rc returned;
    uint32_t len;
    if (!edgekit_build_case(item)) {
        return false;
    }
    returned = edgekit_run(&outcome);
    len = outcome.len;
    memcpy(before, edgekit_event(), sizeof before);
    if (!edgekit_build_case(item)) {
        return false;
    }
    edgekit_config()->door = &access_door_fresh()->door;
    return edgekit_run(&outcome) == returned && outcome.len == len && memcmp(before, edgekit_event(), sizeof before) == 0;
}

static size_t enforced_same(size_t count) {
    size_t done = 0;
    for (size_t index = 0; index < count; index++) {
        if (cases[index].mode == EDGEKIT_MODE_ENFORCE && door_changes_no_byte(&cases[index])) {
            done++;
        }
    }
    return done;
}

static void t_a_door_without_a_cookie_changes_no_byte(ctest_t *test) {
    size_t done = enforced_same(edgekit_token_cases(cases, CASES));
    done += enforced_same(edgekit_request_cases(cases, CASES));
    CHECK_EQ_U64(test, done, ENFORCED);
}

CTEST_SUITE("access_door_wipe",
            {"the_cookie_is_in_no_event", t_the_cookie_is_in_no_event},
            {"a_copy_is_wiped_also_behind_another_value", t_a_copy_is_wiped_also_behind_another_value},
            {"two_copies_are_wiped", t_two_copies_are_wiped},
            {"the_cookie_is_wiped_when_nobody_is_let_in", t_the_cookie_is_wiped_when_nobody_is_let_in},
            {"the_cookie_is_wiped_in_every_refusal", t_the_cookie_is_wiped_in_every_refusal},
            {"the_cookie_is_wiped_in_a_stored_header", t_the_cookie_is_wiped_in_a_stored_header},
            {"a_cookie_that_opens_nothing_is_wiped_too", t_a_cookie_that_opens_nothing_is_wiped_too},
            {"the_cookie_is_not_in_a_refused_path", t_the_cookie_is_not_in_a_refused_path},
            {"an_unfinished_request_stays_as_it_is", t_an_unfinished_request_stays_as_it_is},
            {"a_door_without_a_cookie_changes_no_byte", t_a_door_without_a_cookie_changes_no_byte})
