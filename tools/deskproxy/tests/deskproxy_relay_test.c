#include <errno.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/deskproxy/tests/deskproxy_kit.h"

enum { RELAY_BYTES = 200000, RELAY_ANSWER = 39, RELAY_REQUEST = 37 };

static char relay_big[RELAY_BYTES + 1];
static char relay_request[RELAY_BYTES + RELAY_REQUEST + 1];

static void relay_fill(void) {
    for (size_t index = 0; index < RELAY_BYTES; index++) {
        relay_big[index] = (char)('a' + (char)(index * 7u % 26u));
    }
    relay_big[RELAY_BYTES] = '\0';
}

static deskproxy_kit_world *relay_begin(const char *after, const char *answer) {
    deskproxy_kit_world *world = deskproxy_kit_state();
    deskproxy_kit_reset("shop.example\n");
    memcpy(relay_request, "CONNECT shop.example:443 HTTP/1.1\r\n\r\n", RELAY_REQUEST);
    strcpy(relay_request + RELAY_REQUEST, after);
    deskproxy_kit_input(&world->guest, relay_request);
    deskproxy_kit_input(&world->outside, answer);
    return world;
}

static bool relay_guest_got(const char *text) {
    const deskproxy_kit_end *guest = &deskproxy_kit_state()->guest;
    size_t length = strlen(text);
    return guest->output_used == RELAY_ANSWER + length && memcmp(guest->output + RELAY_ANSWER, text, length) == 0;
}

static void relay_both_ways(ctest_t *test) {
    relay_fill();
    deskproxy_kit_world *world = relay_begin(relay_big, relay_big);
    world->guest.take = 700u;
    world->outside.take = 1300u;
    CHECK_EQ_I64(test, deskproxy_kit_serve(), DESKPROXY_ALLOWED);
    CHECK(test, deskproxy_kit_said(&world->outside, relay_big));
    CHECK(test, relay_guest_got(relay_big));
    CHECK_EQ_U64(test, world->guest.finished_count, 1u);
    CHECK_EQ_U64(test, world->outside.finished_count, 1u);
    CHECK_EQ_I64(test, world->net.open_sockets, 0);
}

static void relay_early_bytes(ctest_t *test) {
    deskproxy_kit_world *world = relay_begin("hello with the head", "");
    CHECK_EQ_I64(test, deskproxy_kit_serve(), DESKPROXY_ALLOWED);
    CHECK(test, deskproxy_kit_said(&world->outside, "hello with the head"));
}

static void relay_guest_ends_first(ctest_t *test) {
    relay_fill();
    deskproxy_kit_world *world = relay_begin("ask", relay_big);
    world->outside.readable_at = 30000u;
    world->outside.take = 1000u;
    world->outside.read_pause = 10u;
    CHECK_EQ_I64(test, deskproxy_kit_serve(), DESKPROXY_ALLOWED);
    CHECK_EQ_U64(test, world->outside.finished_at, 1000u);
    CHECK_EQ_U64(test, world->outside.output_used, 3u);
    CHECK(test, relay_guest_got(relay_big));
    CHECK_EQ_U64(test, world->guest.finished_at, 32000u);
}

static void relay_outside_ends_first(ctest_t *test) {
    relay_fill();
    deskproxy_kit_world *world = relay_begin(relay_big, "bye");
    world->guest.take = 1000u;
    world->guest.read_pause = 10u;
    CHECK_EQ_I64(test, deskproxy_kit_serve(), DESKPROXY_ALLOWED);
    CHECK(test, world->guest.finished_at < world->outside.finished_at);
    CHECK(test, relay_guest_got("bye"));
    CHECK(test, deskproxy_kit_said(&world->outside, relay_big));
}

static void relay_slow_receiver(ctest_t *test) {
    relay_fill();
    deskproxy_kit_world *world = relay_begin("short question", relay_big);
    world->guest.accept = 1000u;
    world->guest.write_pause = 1000u;
    CHECK_EQ_I64(test, deskproxy_kit_serve(), DESKPROXY_ALLOWED);
    CHECK(test, deskproxy_kit_said(&world->outside, "short question"));
    CHECK_EQ_U64(test, world->outside.finished_at, 1000u);
    CHECK(test, relay_guest_got(relay_big));
    CHECK(test, world->now > 200000u);
}

static void relay_idle_limit(ctest_t *test) {
    deskproxy_kit_world *world = relay_begin("ask", "answer");
    world->guest.silent_after = true;
    world->outside.silent_after = true;
    world->outside.readable_at = 200000u;
    CHECK_EQ_I64(test, deskproxy_kit_serve(), DESKPROXY_ALLOWED);
    CHECK(test, relay_guest_got("answer"));
    CHECK_EQ_U64(test, world->now, 500000u);
    CHECK_EQ_I64(test, world->net.open_sockets, 0);
}

static void relay_receiver_that_stops(ctest_t *test) {
    relay_fill();
    deskproxy_kit_world *world = relay_begin("ask", relay_big);
    world->guest.silent_after = true;
    world->guest.accept = 1000u;
    world->guest.write_pause = 10000000u;
    CHECK_EQ_I64(test, deskproxy_kit_serve(), DESKPROXY_ALLOWED);
    CHECK_EQ_U64(test, world->now, 301000u);
}

static void relay_outside_disappears(ctest_t *test) {
    deskproxy_kit_world *world = relay_begin("question", "half");
    world->outside.send_breaks_at = 0u;
    world->outside.last_result = -ECONNRESET;
    CHECK_EQ_I64(test, deskproxy_kit_serve(), DESKPROXY_ALLOWED);
    CHECK(test, relay_guest_got("half"));
    CHECK_EQ_U64(test, world->guest.finished_count, 1u);
    CHECK_EQ_I64(test, world->net.open_sockets, 0);
}

static void relay_guest_disappears(ctest_t *test) {
    relay_fill();
    deskproxy_kit_world *world = relay_begin("", relay_big);
    world->guest.send_breaks_at = 1000u;
    world->guest.last_result = -ECONNRESET;
    CHECK_EQ_I64(test, deskproxy_kit_serve(), DESKPROXY_ALLOWED);
    CHECK_EQ_U64(test, world->outside.finished_count, 1u);
    CHECK_EQ_U64(test, world->now, 1000u);
    CHECK_EQ_I64(test, world->net.open_sockets, 0);
}

static void relay_guest_hangs_up(ctest_t *test) {
    deskproxy_kit_world *world = relay_begin("last words", "");
    world->guest.gone_at = 1000u;
    world->outside.silent_after = true;
    CHECK_EQ_I64(test, deskproxy_kit_serve(), DESKPROXY_ALLOWED);
    CHECK(test, deskproxy_kit_said(&world->outside, "last words"));
    CHECK_EQ_U64(test, world->now, 1000u);
    CHECK_EQ_I64(test, world->net.open_sockets, 0);
    world = relay_begin("last words", "");
    world->guest.gone_at = 9000u;
    world->outside.silent_after = true;
    CHECK_EQ_I64(test, deskproxy_kit_serve(), DESKPROXY_ALLOWED);
    CHECK_EQ_U64(test, world->now, 9000u);
}

static void relay_guest_hangs_up_unsent(ctest_t *test) {
    relay_fill();
    deskproxy_kit_world *world = relay_begin(relay_big, "");
    world->guest.gone_at = 1000u;
    world->outside.silent_after = true;
    world->outside.accept = 10000u;
    world->outside.write_pause = 1000u;
    CHECK_EQ_I64(test, deskproxy_kit_serve(), DESKPROXY_ALLOWED);
    CHECK(test, deskproxy_kit_said(&world->outside, relay_big));
    CHECK(test, world->waits < 60u);
}

static void relay_guest_finished_site_silent(ctest_t *test) {
    deskproxy_kit_world *world = relay_begin("ask", "answer");
    world->outside.readable_at = 31001u;
    CHECK_EQ_I64(test, deskproxy_kit_serve(), DESKPROXY_ALLOWED);
    CHECK_EQ_U64(test, world->now, 31000u);
    CHECK(test, relay_guest_got(""));
    CHECK_EQ_I64(test, world->net.open_sockets, 0);
    world = relay_begin("ask", "answer");
    world->guest.readable_at = 1000u;
    world->guest.take = RELAY_REQUEST;
    world->guest.read_pause = 100000u;
    world->outside.readable_at = 220999u;
    CHECK_EQ_I64(test, deskproxy_kit_serve(), DESKPROXY_ALLOWED);
    CHECK(test, relay_guest_got("answer"));
}

static void relay_slow_reader_after_its_end(ctest_t *test) {
    relay_fill();
    deskproxy_kit_world *world = relay_begin("ask", relay_big);
    world->guest.accept = 100000u;
    world->guest.write_pause = 40000u;
    CHECK_EQ_I64(test, deskproxy_kit_serve(), DESKPROXY_ALLOWED);
    CHECK(test, relay_guest_got(relay_big));
}

static void relay_interrupted(ctest_t *test) {
    deskproxy_kit_world *world = relay_begin("ask", "answer");
    world->guest.take = RELAY_REQUEST;
    world->outside.readable_at = 5000u;
    world->interrupts = 5u;
    CHECK_EQ_I64(test, deskproxy_kit_serve(), DESKPROXY_ALLOWED);
    CHECK(test, relay_guest_got("answer"));
}

static void relay_broken_wait(ctest_t *test) {
    deskproxy_kit_world *world = relay_begin("ask", "answer");
    world->wait_result = -EINVAL;
    CHECK_EQ_I64(test, deskproxy_kit_serve(), DESKPROXY_ALLOWED);
    CHECK_EQ_U64(test, world->waits, 1u);
    CHECK_EQ_I64(test, world->net.open_sockets, 0);
}

static void relay_sleeps_while_quiet(ctest_t *test) {
    deskproxy_kit_world *world = relay_begin("ask", "answer");
    world->guest.silent_after = true;
    world->outside.readable_at = 200000u;
    CHECK_EQ_I64(test, deskproxy_kit_serve(), DESKPROXY_ALLOWED);
    CHECK(test, relay_guest_got("answer"));
    CHECK(test, world->waits < 12u);
}

CTEST_SUITE("deskproxy_relay", {"both_ways", relay_both_ways}, {"early_bytes", relay_early_bytes},
            {"guest_ends_first", relay_guest_ends_first}, {"outside_ends_first", relay_outside_ends_first},
            {"slow_receiver", relay_slow_receiver}, {"idle_limit", relay_idle_limit},
            {"receiver_that_stops", relay_receiver_that_stops}, {"outside_disappears", relay_outside_disappears},
            {"guest_disappears", relay_guest_disappears}, {"interrupted", relay_interrupted},
            {"guest_hangs_up", relay_guest_hangs_up}, {"guest_hangs_up_unsent", relay_guest_hangs_up_unsent},
            {"guest_finished_site_silent", relay_guest_finished_site_silent},
            {"slow_reader_after_its_end", relay_slow_reader_after_its_end},
            {"broken_wait", relay_broken_wait}, {"sleeps_while_quiet", relay_sleeps_while_quiet})
