#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/io/httpsx/tests/kit.h"
#include "tls_peer.h"

static const char SPENT_HOST[] = TLS_PEER_HOST;
static const char SPENT_WHOLE[] = "HTTP/1.1 204 No Content\r\n\r\n";
static const char SPENT_SHORT[] = "HTTP/1.1 200 OK\r\nContent-Length: 5\r\n\r\nab";

static pnet_sys_t slow_net;
static uint64_t extra_ms;
static uint64_t connect_takes_ms;

static uint64_t spent_now(void *context) {
    (void)context;
    return kit_now() + extra_ms;
}

static const ports_clock_ops_t SPENT_CLOCK = {spent_now};

static int64_t slow_connect(void *context, int handle, const pnet_addr_t *address, uint16_t port) {
    extra_ms += connect_takes_ms;
    return kit_net()->connect(context, handle, address, port);
}

static bool spent_ready(kit_conn_t how) {
    httpsx_config_t config;
    httpsx_kit_reset();
    extra_ms = 0;
    connect_takes_ms = 0;
    kit_dns_cstr(SPENT_HOST, 7u);
    kit_addr(7u, how, KIT_ID_VALID);
    kit_answer_cstr(SPENT_WHOLE, KIT_END_HANG);
    slow_net = *kit_net();
    slow_net.connect = slow_connect;
    config = httpsx_kit_config();
    config.net = &slow_net;
    config.clock.ops = &SPENT_CLOCK;
    return httpsx_init(kit_x(), &config);
}

static httpsx_rc_t spent_get(void) {
    httpsx_response_t response;
    httpsx_request_t request = kit_get(SPENT_HOST, "/");
    return kit_exchange(&request, 100u, &response);
}

static bool spent_is(uint32_t lookup, uint32_t connect, uint32_t handshake, uint32_t answer) {
    httpsx_spent_t spent = httpsx_spent(kit_x());
    return spent.millis[HTTPSX_PHASE_LOOKUP] == lookup && spent.millis[HTTPSX_PHASE_CONNECT] == connect &&
           spent.millis[HTTPSX_PHASE_HANDSHAKE] == handshake && spent.millis[HTTPSX_PHASE_ANSWER] == answer;
}

static void t_the_time_of_the_name_is_the_look_up(ctest_t *test) {
    CHECK(test, spent_ready(KIT_ACCEPT));
    kit_lookup_takes(250);
    CHECK_EQ_U64(test, spent_get(), HTTPSX_OK);
    CHECK(test, spent_is(250, 0, 0, 0));
}

static void t_the_time_until_the_peer_accepts_is_the_connect(ctest_t *test) {
    CHECK(test, spent_ready(KIT_SLOW));
    CHECK_EQ_U64(test, spent_get(), HTTPSX_OK);
    CHECK(test, spent_is(0, 6000, 0, 0));
    CHECK(test, spent_ready(KIT_ACCEPT_AT_ONCE));
    connect_takes_ms = 40;
    CHECK_EQ_U64(test, spent_get(), HTTPSX_OK);
    CHECK(test, spent_is(0, 40, 0, 0));
    CHECK(test, spent_ready(KIT_STALL));
    CHECK_EQ_U64(test, spent_get(), HTTPSX_E_TIMEOUT);
    CHECK(test, spent_is(0, 10000, 0, 0));
}

static void t_a_peer_silent_after_the_connect_is_the_handshake(ctest_t *test) {
    CHECK(test, spent_ready(KIT_MUTE));
    CHECK_EQ_U64(test, spent_get(), HTTPSX_E_TIMEOUT);
    CHECK(test, spent_is(0, 0, 10000, 0));
}

static void t_a_peer_silent_after_the_request_is_the_answer(ctest_t *test) {
    CHECK(test, spent_ready(KIT_SLOW));
    kit_answer_cstr(SPENT_SHORT, KIT_END_HANG);
    kit_lookup_takes(250);
    CHECK_EQ_U64(test, spent_get(), HTTPSX_E_TIMEOUT);
    CHECK(test, spent_is(250, 6000, 0, 3750));
}

static void t_two_tries_in_one_exchange_are_added_up(ctest_t *test) {
    CHECK(test, spent_ready(KIT_ACCEPT));
    connect_takes_ms = 30;
    kit_lookup_takes(250);
    CHECK_EQ_U64(test, spent_get(), HTTPSX_OK);
    CHECK(test, spent_is(250, 30, 0, 0));
    CHECK_EQ_U64(test, spent_get(), HTTPSX_OK);
    CHECK(test, spent_is(0, 30, 0, 0));
    kit_addr(7u, KIT_REFUSE, KIT_ID_VALID);
    CHECK_EQ_U64(test, spent_get(), HTTPSX_E_UNREACHABLE);
    CHECK_EQ_U64(test, kit_lookups(), 2);
    CHECK(test, spent_is(250, 60, 0, 0));
}

static void t_a_refused_call_and_a_missing_client_spent_nothing(ctest_t *test) {
    httpsx_request_t request = kit_get(SPENT_HOST, "/");
    httpsx_spent_t nothing = httpsx_spent(NULL);
    for (uint8_t part = 0; part < HTTPSX_PHASES; part++) CHECK_EQ_U64(test, nothing.millis[part], 0);
    CHECK(test, spent_ready(KIT_SLOW));
    CHECK(test, spent_is(0, 0, 0, 0));
    CHECK_EQ_U64(test, spent_get(), HTTPSX_OK);
    CHECK(test, spent_is(0, 6000, 0, 0));
    CHECK_EQ_U64(test, kit_exchange(&request, 0u, NULL), HTTPSX_E_REQUEST);
    CHECK(test, spent_is(0, 0, 0, 0));
}

static void t_a_figure_ends_at_the_largest_and_never_goes_below_zero(ctest_t *test) {
    CHECK(test, spent_ready(KIT_ACCEPT));
    kit_lookup_takes(4294967294u);
    CHECK_EQ_U64(test, spent_get(), HTTPSX_E_TIMEOUT);
    CHECK_EQ_U64(test, httpsx_spent(kit_x()).millis[HTTPSX_PHASE_LOOKUP], 4294967294u);
    CHECK(test, spent_ready(KIT_ACCEPT));
    kit_lookup_takes(4294967296u);
    CHECK_EQ_U64(test, spent_get(), HTTPSX_E_TIMEOUT);
    CHECK_EQ_U64(test, httpsx_spent(kit_x()).millis[HTTPSX_PHASE_LOOKUP], 4294967295u);
    CHECK(test, spent_ready(KIT_ACCEPT));
    kit_lookup_takes(UINT64_MAX);
    CHECK_EQ_U64(test, spent_get(), HTTPSX_OK);
    CHECK(test, spent_is(0, 0, 0, 0));
}

static httpsx_rc_t two_refused_tries_of(uint64_t millis) {
    static char room[100];
    httpsx_response_t response;
    httpsx_request_t request = kit_get(SPENT_HOST, "/");
    httpsx_call_t call = {.request = &request, .deadline_ms = UINT64_MAX - 1u, .body = room, .cap = sizeof room,
                          .response = &response};
    if (!spent_ready(KIT_ACCEPT) || spent_get() != HTTPSX_OK) return HTTPSX_E_REQUEST;
    kit_addr(7u, KIT_REFUSE, KIT_ID_VALID);
    connect_takes_ms = millis;
    return httpsx_exchange_headers(kit_x(), &call);
}

static void t_a_sum_of_two_tries_ends_at_the_largest(ctest_t *test) {
    CHECK_EQ_U64(test, two_refused_tries_of(2147483647u), HTTPSX_E_UNREACHABLE);
    CHECK(test, spent_is(0, 4294967294u, 0, 0));
    CHECK_EQ_U64(test, two_refused_tries_of(2147483648u), HTTPSX_E_UNREACHABLE);
    CHECK(test, spent_is(0, 4294967295u, 0, 0));
}

CTEST_SUITE("spent", {"the_time_of_the_name_is_the_look_up", t_the_time_of_the_name_is_the_look_up},
            {"the_time_until_the_peer_accepts_is_the_connect", t_the_time_until_the_peer_accepts_is_the_connect},
            {"a_peer_silent_after_the_connect_is_the_handshake", t_a_peer_silent_after_the_connect_is_the_handshake},
            {"a_peer_silent_after_the_request_is_the_answer", t_a_peer_silent_after_the_request_is_the_answer},
            {"two_tries_in_one_exchange_are_added_up", t_two_tries_in_one_exchange_are_added_up},
            {"a_refused_call_and_a_missing_client_spent_nothing", t_a_refused_call_and_a_missing_client_spent_nothing},
            {"a_sum_of_two_tries_ends_at_the_largest", t_a_sum_of_two_tries_ends_at_the_largest},
            {"a_figure_ends_at_the_largest_and_never_goes_below_zero", t_a_figure_ends_at_the_largest_and_never_goes_below_zero})
