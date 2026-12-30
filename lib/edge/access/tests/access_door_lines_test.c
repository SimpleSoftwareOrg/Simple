#include <string.h>

#include "ctest/ctest.h"
#include "lib/edge/access/tests/access_door_kit.h"

enum { SIGNS = 43 };

static const char same_page[] = "same-origin";
static const int64_t whole_turn_s = INT64_C(1) << 58;

static edgekit_outcome outcome;

static access_door_ask page_ask(void) {
    return (access_door_ask){.cookie = access_door_cookie_ana, .origin = edgekit_origin, .site = same_page};
}

static void received_as(ctest_t *test, const access_door_ask *ask, const char *kid, uint8_t present) {
    CHECK_EQ_U64(test, access_door_send(ask, &outcome), EDGE_RECEIVED);
    CHECK(test, access_door_is(outcome.kid, kid));
    CHECK_EQ_U64(test, outcome.check.present, present);
}

static void t_a_second_line_counts_also_when_it_is_the_first_of_all(ctest_t *test) {
    access_door_ask ask = page_ask();
    (void)access_door_fresh();
    ask.line = "POST /mcp HTTP/1.1\r\nCookie: __Host-door=AAECAwQFBgcICQoLDA0ODxAREhMUFRYXGBkaGxwdHh8";
    ask.cookie = "other=1";
    received_as(test, &ask, "", 0);
    ask = page_ask();
    ask.line = "POST /mcp HTTP/1.1\r\nOrigin: https://app.club-team.example.net";
    received_as(test, &ask, "", 0);
    ask.line = "POST /mcp HTTP/1.1\r\nSec-Fetch-Site: same-origin";
    received_as(test, &ask, "", 0);
}

static void t_a_line_with_a_like_name_does_not_count(ctest_t *test) {
    access_door_ask ask = page_ask();
    (void)access_door_fresh();
    ask.more = "Custom: 1\r\nCookia: 1\r\nRookie: 1\r\nCookies: 1\r\nOrigen: 1\r\nSec-Fetch-Mode: cors\r\nSec-Fetch-Side: 1\r\n";
    received_as(test, &ask, "door:21", 1);
}

static void t_a_time_that_cannot_be_counted_opens_nothing(ctest_t *test) {
    access_door_ask ask = page_ask();
    access_door_world *world = access_door_fresh();
    world->now_utc = EDGEKIT_NOW;
    received_as(test, &ask, "door:21", 1);
    world->now_utc = EDGEKIT_NOW + whole_turn_s;
    received_as(test, &ask, "", 0);
    world->now_utc = EDGEKIT_NOW - whole_turn_s;
    received_as(test, &ask, "", 0);
}

static void t_every_copy_goes_when_the_value_before_is_a_sign_short(ctest_t *test) {
    access_door_ask ask = page_ask();
    (void)access_door_fresh();
    ask.cookie = "__Host-door=xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx ; "
                 "__Host-door=AAECAwQFBgcICQoLDA0ODxAREhMUFRYXGBkaGxwdHh8";
    ask.more = "Mcp-Name: AAECAwQFBgcICQoLDA0ODxAREhMUFRYXGBkaGxwdHh8\r\n";
    ask.body = "[AAECAwQFBgcICQoLDA0ODxAREhMUFRYXGBkaGxwdHh8,AAECAwQFBgcICQoLDA0ODxAREhMUFRYXGBkaGxwdHh8]";
    received_as(test, &ask, "", 0);
    CHECK_EQ_U64(test, outcome.name.len, SIGNS);
    CHECK_EQ_U64(test, outcome.body.len, 2 * SIGNS + 3);
    CHECK(test, edgekit_zero((const unsigned char *)outcome.name.ptr, SIGNS));
    CHECK(test, outcome.body.ptr[0] == '[' && outcome.body.ptr[SIGNS + 1] == ',' && outcome.body.ptr[2 * SIGNS + 2] == ']');
    CHECK(test, !edgekit_contains(edgekit_event(), EDGEKIT_EVENT_BYTES, core_str_from_cstr(access_door_ana)));
}

CTEST_SUITE("access_door_lines",
            {"a_second_line_counts_also_when_it_is_the_first_of_all", t_a_second_line_counts_also_when_it_is_the_first_of_all},
            {"a_line_with_a_like_name_does_not_count", t_a_line_with_a_like_name_does_not_count},
            {"a_time_that_cannot_be_counted_opens_nothing", t_a_time_that_cannot_be_counted_opens_nothing},
            {"every_copy_goes_when_the_value_before_is_a_sign_short", t_every_copy_goes_when_the_value_before_is_a_sign_short})
