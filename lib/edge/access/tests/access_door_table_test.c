#include "ctest/ctest.h"
#include "lib/edge/access/tests/access_door_kit.h"

typedef struct table_row {
    const char *kid;
    const char *email;
    uint32_t len;
    uint8_t present;
    uint8_t verdict;
    uint8_t verdict_class;
} table_row;

static const table_row outside_person = {"5c1f0e7a", "ana@example.org", 85, 1, 0, 0};
static const table_row door_person = {"door:21", "ana@example.org", 84, 1, 0, 0};
static const table_row nobody = {"", "", 62, 0, 0, 0};
static const table_row local_plain = {"", "local@localhost", 77, 1, 0, 0};
static const table_row local_named = {"local", "local@localhost", 82, 1, 0, 0};
static const table_row outside_two = {"5c1f0e7a", "", 56, 1, 0, 0};
static const table_row outside_bad = {"5c1f0e7a", "", 56, 1, 8, 1};
static const table_row local_nothing = {"", "", 48, 0, 0, 0};
static const table_row local_two = {"", "", 48, 1, 0, 0};
static const table_row local_bad = {"", "", 48, 1, 8, 1};
static const char wrong_local[] = "test-local-credential-000000000X";

static edgekit_outcome outcome;

static access_door_ask page_ask(const char *token, const char *cookie) {
    return (access_door_ask){.token = token, .cookie = cookie, .origin = edgekit_origin, .site = "same-origin"};
}

static access_door_ask local_ask(const char *token, const char *cookie) {
    access_door_ask ask = page_ask(token, cookie);
    ask.local = true;
    return ask;
}

static void seen_as(ctest_t *test, const table_row *row) {
    CHECK_EQ_U64(test, outcome.len, row->len);
    CHECK_EQ_U64(test, outcome.check.present, row->present);
    CHECK_EQ_U64(test, outcome.check.checked, row->present);
    CHECK_EQ_U64(test, outcome.check.verdict, row->verdict);
    CHECK_EQ_U64(test, outcome.check.verdict_class, row->verdict_class);
    CHECK_EQ_U64(test, outcome.check.mode, EDGEKIT_MODE_ENFORCE);
    CHECK(test, access_door_is(outcome.kid, row->kid));
    CHECK(test, access_door_is(outcome.email, row->email));
}

static void received(ctest_t *test, access_door_ask ask, bool shut, const table_row *row) {
    ask.shut = shut;
    CHECK_EQ_U64(test, access_door_send(&ask, &outcome), EDGE_RECEIVED);
    CHECK_EQ_U64(test, outcome.admission.kind, row->present == 1 ? CALLER_ADMIT_EMAIL : CALLER_ADMIT_NONE);
    seen_as(test, row);
}

static void refused(ctest_t *test, access_door_ask ask, bool shut, const table_row *row) {
    ask.shut = shut;
    CHECK_EQ_U64(test, access_door_send(&ask, &outcome), EDGE_REFUSED);
    CHECK_EQ_U64(test, outcome.refused.reason, HTTP_REFUSED_FORGED);
    CHECK_EQ_U64(test, outcome.refused.status, 403);
    seen_as(test, row);
}

static void refused_beside_every_session(ctest_t *test, access_door_ask ask, const table_row *row) {
    access_door_world *world = access_door_fresh();
    refused(test, ask, false, row);
    CHECK(test, access_door_same_shut(ask));
    ask.cookie = access_door_cookie_ana;
    refused(test, ask, false, row);
    CHECK(test, access_door_same_shut(ask));
    world->sessions.rows[0].until_us = access_door_now_us();
    refused(test, ask, false, row);
    CHECK(test, access_door_same_shut(ask));
}

static void t_an_outside_token_alone_is_as_before(ctest_t *test) {
    access_door_ask ask = page_ask(edgekit_token_ok, NULL);
    (void)access_door_fresh();
    received(test, ask, false, &outside_person);
    CHECK(test, access_door_same_shut(ask));
}

static void t_a_session_alone_opens(ctest_t *test) {
    access_door_ask ask = page_ask(NULL, access_door_cookie_ana);
    (void)access_door_fresh();
    received(test, ask, false, &door_person);
    received(test, ask, true, &nobody);
}

static void t_token_and_session_of_one_person_open(ctest_t *test) {
    access_door_ask ask = page_ask(edgekit_token_ok, access_door_cookie_ana);
    (void)access_door_fresh();
    received(test, ask, false, &door_person);
    CHECK_EQ_U64(test, outcome.check.times, 0);
    received(test, ask, true, &outside_person);
}

static void t_token_and_session_of_two_people_are_refused(ctest_t *test) {
    access_door_ask ask = page_ask(edgekit_token_ok, access_door_cookie_boris);
    (void)access_door_fresh();
    refused(test, ask, false, &outside_two);
    received(test, ask, true, &outside_person);
}

static void t_a_bad_token_is_refused_beside_every_session(ctest_t *test) {
    refused_beside_every_session(test, page_ask(edgekit_token_text(EDGEKIT_PERSON_BAD).ptr, NULL), &outside_bad);
}

static void t_nothing_good_is_as_before(ctest_t *test) {
    access_door_ask ask = page_ask(NULL, NULL);
    access_door_world *world = access_door_fresh();
    received(test, ask, false, &nobody);
    CHECK(test, access_door_same_shut(ask));
    world->sessions.rows[0].until_us = access_door_now_us();
    ask.cookie = access_door_cookie_ana;
    received(test, ask, false, &nobody);
    CHECK(test, access_door_same_shut(ask));
}

static void t_a_local_token_alone_is_named_local(ctest_t *test) {
    access_door_ask ask = local_ask(access_door_local, NULL);
    (void)access_door_fresh();
    received(test, ask, false, &local_named);
    received(test, ask, true, &local_plain);
}

static void t_local_mode_takes_a_session_without_a_token(ctest_t *test) {
    access_door_ask ask = local_ask(NULL, access_door_cookie_ana);
    (void)access_door_fresh();
    received(test, ask, false, &door_person);
    refused(test, ask, true, &local_nothing);
}

static void t_local_mode_without_anything_is_refused(ctest_t *test) {
    access_door_ask ask = local_ask(NULL, NULL);
    access_door_world *world = access_door_fresh();
    refused(test, ask, false, &local_nothing);
    CHECK(test, access_door_same_shut(ask));
    world->sessions.rows[0].until_us = access_door_now_us();
    ask.cookie = access_door_cookie_ana;
    refused(test, ask, false, &local_nothing);
    CHECK(test, access_door_same_shut(ask));
}

static void t_a_local_token_beside_a_session_is_refused(ctest_t *test) {
    access_door_ask ask = local_ask(access_door_local, access_door_cookie_ana);
    access_door_world *world = access_door_fresh();
    refused(test, ask, false, &local_two);
    received(test, ask, true, &local_plain);
    access_door_local_named(world, edgekit_email);
    refused(test, ask, false, &local_two);
}

static void t_a_bad_local_token_is_refused_beside_every_session(ctest_t *test) {
    refused_beside_every_session(test, local_ask(wrong_local, NULL), &local_bad);
}

CTEST_SUITE("access_door_table",
            {"an_outside_token_alone_is_as_before", t_an_outside_token_alone_is_as_before},
            {"a_session_alone_opens", t_a_session_alone_opens},
            {"token_and_session_of_one_person_open", t_token_and_session_of_one_person_open},
            {"token_and_session_of_two_people_are_refused", t_token_and_session_of_two_people_are_refused},
            {"a_bad_token_is_refused_beside_every_session", t_a_bad_token_is_refused_beside_every_session},
            {"nothing_good_is_as_before", t_nothing_good_is_as_before},
            {"a_local_token_alone_is_named_local", t_a_local_token_alone_is_named_local},
            {"local_mode_takes_a_session_without_a_token", t_local_mode_takes_a_session_without_a_token},
            {"local_mode_without_anything_is_refused", t_local_mode_without_anything_is_refused},
            {"a_local_token_beside_a_session_is_refused", t_a_local_token_beside_a_session_is_refused},
            {"a_bad_local_token_is_refused_beside_every_session", t_a_bad_local_token_is_refused_beside_every_session})
