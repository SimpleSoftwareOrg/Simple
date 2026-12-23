#include <errno.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/deskproxy/tests/deskproxy_kit.h"

static char head_text[DESKPROXY_HEAD_BYTES + 64];

static void head_fill(size_t length) {
    static const char start[] = "CONNECT shop.example:443 HTTP/1.1\r\nX: ";
    memset(head_text, 'a', length);
    memcpy(head_text, start, sizeof start - 1u);
    memcpy(head_text + length - 4u, "\r\n\r\n", 4u);
    head_text[length] = '\0';
    deskproxy_kit_input(&deskproxy_kit_state()->guest, head_text);
}

static void head_longest(ctest_t *test) {
    deskproxy_kit_reset("shop.example\n");
    head_fill(8192u);
    CHECK_EQ_I64(test, deskproxy_kit_serve(), DESKPROXY_ALLOWED);
}

static void head_too_long(ctest_t *test) {
    deskproxy_kit_reset("shop.example\n");
    head_fill(8193u);
    CHECK_EQ_I64(test, deskproxy_kit_serve(), DESKPROXY_LONG_HEAD);
    CHECK(test, deskproxy_kit_refused("1970-01-01T00:00:00Z - - refused long-head\n"));
    CHECK_EQ_U64(test, deskproxy_kit_state()->net.resolve_calls, 0u);
}

static void head_byte_by_byte(ctest_t *test) {
    deskproxy_kit_world *world = deskproxy_kit_state();
    deskproxy_kit_reset("shop.example\n");
    deskproxy_kit_input(&world->guest, "CONNECT shop.example:443 HTTP/1.1\r\n\r\n");
    world->guest.take = 1u;
    world->guest.read_pause = 100u;
    CHECK_EQ_I64(test, deskproxy_kit_serve(), DESKPROXY_ALLOWED);
}

static void head_slow(ctest_t *test) {
    deskproxy_kit_world *world = deskproxy_kit_state();
    deskproxy_kit_reset("shop.example\n");
    deskproxy_kit_input(&world->guest, "CONNECT shop.example:443 HTTP/1.1\r\n\r\n");
    world->guest.take = 1u;
    world->guest.read_pause = 400u;
    CHECK_EQ_I64(test, deskproxy_kit_serve(), DESKPROXY_SLOW_HEAD);
    CHECK_EQ_U64(test, world->guest.finished_at, 11000u);
    CHECK(test, deskproxy_kit_refused("1970-01-01T00:00:00Z - - refused slow-head\n"));
}

static void head_at_the_last_moment(ctest_t *test) {
    deskproxy_kit_world *world = deskproxy_kit_state();
    deskproxy_kit_reset("shop.example\n");
    deskproxy_kit_input(&world->guest, "CONNECT shop.example:443 HTTP/1.1\r\n\r\n");
    world->guest.readable_at = 10999u;
    CHECK_EQ_I64(test, deskproxy_kit_serve(), DESKPROXY_ALLOWED);
    deskproxy_kit_reset("shop.example\n");
    deskproxy_kit_input(&world->guest, "CONNECT shop.example:443 HTTP/1.1\r\n\r\n");
    world->guest.readable_at = 11000u;
    world->guest.take = 1u;
    CHECK_EQ_I64(test, deskproxy_kit_serve(), DESKPROXY_SLOW_HEAD);
}

static void head_silent(ctest_t *test) {
    deskproxy_kit_world *world = deskproxy_kit_state();
    deskproxy_kit_reset("shop.example\n");
    world->guest.silent_after = true;
    CHECK_EQ_I64(test, deskproxy_kit_serve(), DESKPROXY_NO_REQUEST);
    CHECK(test, deskproxy_kit_left_unanswered("1970-01-01T00:00:00Z - - refused no-request\n"));
    CHECK_EQ_U64(test, world->now, 11000u);
}

static void head_one_byte(ctest_t *test) {
    deskproxy_kit_world *world = deskproxy_kit_state();
    deskproxy_kit_reset("shop.example\n");
    deskproxy_kit_input(&world->guest, "C");
    world->guest.silent_after = true;
    CHECK_EQ_I64(test, deskproxy_kit_serve(), DESKPROXY_SLOW_HEAD);
    CHECK(test, deskproxy_kit_refused("1970-01-01T00:00:00Z - - refused slow-head\n"));
}

static void head_missing(ctest_t *test) {
    deskproxy_kit_reset("shop.example\n");
    CHECK_EQ_I64(test, deskproxy_kit_serve(), DESKPROXY_NO_REQUEST);
    CHECK(test, deskproxy_kit_left_unanswered("1970-01-01T00:00:00Z - - refused no-request\n"));
}

static void head_cut_off(ctest_t *test) {
    deskproxy_kit_reset("shop.example\n");
    deskproxy_kit_input(&deskproxy_kit_state()->guest, "CONNECT shop.example:443 HTTP/1.1\r\n");
    CHECK_EQ_I64(test, deskproxy_kit_serve(), DESKPROXY_BAD_REQUEST);
    CHECK(test, deskproxy_kit_refused("1970-01-01T00:00:00Z - - refused bad-request\n"));
}

static void head_broken_link(ctest_t *test) {
    deskproxy_kit_reset("shop.example\n");
    deskproxy_kit_state()->guest.last_result = -ECONNRESET;
    CHECK_EQ_I64(test, deskproxy_kit_serve(), DESKPROXY_NO_REQUEST);
    CHECK(test, deskproxy_kit_left_unanswered("1970-01-01T00:00:00Z - - refused no-request\n"));
}

static void head_interrupted(ctest_t *test) {
    deskproxy_kit_world *world = deskproxy_kit_state();
    deskproxy_kit_reset("shop.example\n");
    deskproxy_kit_input(&world->guest, "CONNECT shop.example:443 HTTP/1.1\r\n\r\n");
    world->interrupts = 3u;
    CHECK_EQ_I64(test, deskproxy_kit_serve(), DESKPROXY_ALLOWED);
}

static void head_not_a_socket(ctest_t *test) {
    deskproxy_kit_world *world = deskproxy_kit_state();
    deskproxy_kit_reset("shop.example\n");
    world->nonblocking_result = -EBADF;
    CHECK_EQ_I64(test, deskproxy_kit_serve(), DESKPROXY_NO_REQUEST);
    CHECK_EQ_U64(test, world->record_count, 1u);
}

CTEST_SUITE("deskproxy_head", {"longest", head_longest}, {"too_long", head_too_long},
            {"byte_by_byte", head_byte_by_byte}, {"slow", head_slow},
            {"at_the_last_moment", head_at_the_last_moment}, {"silent", head_silent}, {"one_byte", head_one_byte},
            {"missing", head_missing},
            {"cut_off", head_cut_off}, {"broken_link", head_broken_link}, {"interrupted", head_interrupted},
            {"not_a_socket", head_not_a_socket})
