#include <errno.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/deskproxy/tests/deskproxy_kit.h"

static const char open_request[] = "CONNECT shop.example:443 HTTP/1.1\r\n\r\n";
static const char open_answer[] = "HTTP/1.1 200 Connection established\r\n\r\n";

static deskproxy_kit_world *open_begin(void) {
    deskproxy_kit_world *world = deskproxy_kit_state();
    deskproxy_kit_reset("shop.example\n");
    deskproxy_kit_input(&world->guest, open_request);
    return world;
}

static void open_listed_host(ctest_t *test) {
    static const uint8_t public_ip[4] = {8, 8, 4, 4};
    deskproxy_kit_world *world = open_begin();
    CHECK_EQ_I64(test, deskproxy_kit_serve(), DESKPROXY_ALLOWED);
    CHECK_EQ_STR(test, world->record_line, "1970-01-01T00:00:00Z shop.example 443 allowed\n");
    CHECK_EQ_U64(test, world->record_count, 1u);
    CHECK_EQ_STR(test, world->net.resolved, "shop.example");
    CHECK_EQ_U64(test, world->net.resolve_calls, 1u);
    CHECK_EQ_U64(test, world->net.connect_calls, 1u);
    CHECK_EQ_U64(test, world->net.connected[0].family, PNET_V4);
    CHECK_EQ_MEM(test, world->net.connected[0].ip, 4u, public_ip, 4u);
    CHECK_EQ_U64(test, world->net.ports[0], 443u);
    CHECK_EQ_U64(test, world->guest_output_at_record, 0u);
    CHECK(test, deskproxy_kit_said(&world->guest, open_answer));
    CHECK_EQ_I64(test, world->net.open_sockets, 0);
}

static void open_closed_v4(ctest_t *test) {
    static const uint32_t closed[] = {0x7f000001u, 0x0a00020fu, 0xc0a80101u, 0xac101010u, 0xa9fea9feu, 0x64400001u,
                                      0x00000000u, 0xe0000001u, 0xffffffffu};
    for (size_t index = 0; index < sizeof closed / sizeof closed[0]; index++) {
        deskproxy_kit_world *world = open_begin();
        world->net.found.count = 0u;
        deskproxy_kit_v4(closed[index]);
        CHECK_EQ_I64(test, deskproxy_kit_serve(), DESKPROXY_CLOSED_ADDRESS);
        CHECK(test, deskproxy_kit_refused("1970-01-01T00:00:00Z shop.example 443 refused closed-address\n"));
        CHECK_EQ_U64(test, world->net.connect_calls, 0u);
    }
}

static void open_closed_v6(ctest_t *test) {
    static const uint8_t closed[][16] = {
        {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1},
        {0x26, 6, 0x28, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1},
        {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0xff, 0xff, 127, 0, 0, 1},
        {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0xff, 0xff, 192, 168, 1, 1},
        {0, 0x64, 0xff, 0x9b, 0, 0, 0, 0, 0, 0, 0, 0, 10, 0, 0, 1},
        {0xfe, 0x80, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1},
        {0xfd, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1},
        {0xff, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1},
    };
    for (size_t index = 0; index < sizeof closed / sizeof closed[0]; index++) {
        deskproxy_kit_world *world = open_begin();
        world->net.found.count = 0u;
        deskproxy_kit_address(closed[index], PNET_V6);
        CHECK_EQ_I64(test, deskproxy_kit_serve(), DESKPROXY_CLOSED_ADDRESS);
        CHECK_EQ_U64(test, world->net.connect_calls, 0u);
    }
}

static void open_mixed_addresses(ctest_t *test) {
    static const uint8_t public_v6[16] = {0x26, 6, 0x28, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1};
    deskproxy_kit_world *world = open_begin();
    world->net.found.count = 0u;
    deskproxy_kit_v4(0x7f000001u);
    deskproxy_kit_address(public_v6, PNET_V6);
    deskproxy_kit_v4(0xc0a80001u);
    deskproxy_kit_v4(0x08080808u);
    CHECK_EQ_I64(test, deskproxy_kit_serve(), DESKPROXY_ALLOWED);
    CHECK_EQ_U64(test, world->net.connect_calls, 1u);
    CHECK_EQ_U64(test, world->net.connected[0].family, PNET_V4);
    CHECK_EQ_U64(test, world->net.connected[0].ip[0], 8u);
    CHECK_EQ_U64(test, world->net.resolve_calls, 1u);
    CHECK_EQ_I64(test, world->net.open_sockets, 0);
}

static void open_second_address(ctest_t *test) {
    deskproxy_kit_world *world = open_begin();
    deskproxy_kit_v4(0x08080808u);
    world->net.connect_result[0] = -ECONNREFUSED;
    CHECK_EQ_I64(test, deskproxy_kit_serve(), DESKPROXY_ALLOWED);
    CHECK_EQ_U64(test, world->net.connect_calls, 2u);
    CHECK_EQ_U64(test, world->net.connected[1].ip[3], 8u);
    CHECK_EQ_U64(test, world->net.resolve_calls, 1u);
    CHECK_EQ_I64(test, world->net.open_sockets, 0);
}

static void open_unknown_name(ctest_t *test) {
    deskproxy_kit_world *world = open_begin();
    world->net.found.count = 0u;
    CHECK_EQ_I64(test, deskproxy_kit_serve(), DESKPROXY_NO_ADDRESS);
    CHECK(test, deskproxy_kit_refused("1970-01-01T00:00:00Z shop.example 443 refused no-address\n"));
}

static void open_no_answer(ctest_t *test) {
    deskproxy_kit_world *world = open_begin();
    world->net.connect_result[0] = -ECONNREFUSED;
    CHECK_EQ_I64(test, deskproxy_kit_serve(), DESKPROXY_NO_ANSWER);
    CHECK(test, deskproxy_kit_refused("1970-01-01T00:00:00Z shop.example 443 refused no-answer\n"));
}

static void open_connect_time_limit(ctest_t *test) {
    deskproxy_kit_world *world = open_begin();
    for (uint32_t index = 1u; index < 4u; index++) {
        deskproxy_kit_v4(0x08080800u + index);
    }
    for (uint32_t index = 0; index < 4u; index++) {
        world->net.connect_result[index] = -EINPROGRESS;
    }
    world->net.connect_hangs = true;
    CHECK_EQ_I64(test, deskproxy_kit_serve(), DESKPROXY_NO_ANSWER);
    CHECK_EQ_U64(test, world->net.connect_calls, 3u);
    CHECK_EQ_U64(test, world->guest.finished_at, 16000u);
    CHECK_EQ_I64(test, world->net.open_sockets, 0);
}

static void open_late_connect(ctest_t *test) {
    deskproxy_kit_world *world = open_begin();
    world->net.connect_result[0] = -EINPROGRESS;
    world->outside.writable_at = 5900u;
    CHECK_EQ_I64(test, deskproxy_kit_serve(), DESKPROXY_ALLOWED);
    CHECK_EQ_U64(test, world->now, 5900u);
    world = open_begin();
    world->net.connect_result[0] = -EINPROGRESS;
    world->net.late_result = -ECONNREFUSED;
    CHECK_EQ_I64(test, deskproxy_kit_serve(), DESKPROXY_NO_ANSWER);
    CHECK_EQ_I64(test, world->net.open_sockets, 0);
}

static void open_no_socket(ctest_t *test) {
    deskproxy_kit_world *world = open_begin();
    world->net.socket_result = -EMFILE;
    CHECK_EQ_I64(test, deskproxy_kit_serve(), DESKPROXY_NO_ANSWER);
    CHECK_EQ_U64(test, world->net.connect_calls, 0u);
    CHECK_EQ_I64(test, world->net.open_sockets, 0);
}

static void open_number_as_name(ctest_t *test) {
    deskproxy_found found = {.count = 9u};
    CHECK(test, deskproxy_resolve(NULL, "127.0.0.1", &found));
    CHECK_EQ_U64(test, found.count, 1u);
    CHECK_EQ_U64(test, found.rows[0].ip[0], 127u);
    CHECK(test, !deskproxy_address_open(&found.rows[0]));
    CHECK(test, !deskproxy_resolve(NULL, "::1", &found));
    CHECK_EQ_U64(test, found.count, 0u);
}

static deskproxy_kit_world *open_test_begin(const char *request) {
    deskproxy_kit_world *world = deskproxy_kit_state();
    deskproxy_kit_reset("form.test.example\n");
    deskproxy_kit_work()->options.test_name = "form.test.example";
    deskproxy_kit_work()->options.test_path = "/run/site";
    deskproxy_kit_input(&world->guest, request);
    return world;
}

static void open_test_host_plain(ctest_t *test) {
    static const char request[] = "GET http://form.test.example/first HTTP/1.1\r\nHost: form.test.example\r\n\r\n";
    deskproxy_kit_world *world = open_test_begin(request);
    deskproxy_kit_input(&world->outside, "HTTP/1.1 200 OK\r\n\r\npage");
    CHECK_EQ_I64(test, deskproxy_kit_serve(), DESKPROXY_ALLOWED);
    CHECK_EQ_STR(test, world->record_line, "1970-01-01T00:00:00Z form.test.example 80 allowed\n");
    CHECK_EQ_STR(test, world->net.local_path, "/run/site");
    CHECK(test, deskproxy_kit_said(&world->outside, request));
    CHECK(test, deskproxy_kit_said(&world->guest, "HTTP/1.1 200 OK\r\n\r\npage"));
    CHECK_EQ_U64(test, world->net.resolve_calls + world->net.connect_calls, 0u);
    CHECK_EQ_I64(test, world->net.open_sockets, 0);
}

static void open_test_host_connect(ctest_t *test) {
    deskproxy_kit_world *world = open_test_begin("CONNECT form.test.example:443 HTTP/1.1\r\n\r\n");
    CHECK_EQ_I64(test, deskproxy_kit_serve(), DESKPROXY_ALLOWED);
    CHECK_EQ_U64(test, world->net.local_calls, 1u);
    CHECK_EQ_U64(test, world->net.resolve_calls + world->net.connect_calls, 0u);
    CHECK(test, deskproxy_kit_said(&world->guest, open_answer));
}

static void open_test_host_gone(ctest_t *test) {
    static const char line[] = "1970-01-01T00:00:00Z form.test.example 443 refused no-answer\n";
    deskproxy_kit_world *world = open_test_begin("CONNECT form.test.example:443 HTTP/1.1\r\n\r\n");
    world->net.local_result = -ENOENT;
    CHECK_EQ_I64(test, deskproxy_kit_serve(), DESKPROXY_NO_ANSWER);
    CHECK(test, deskproxy_kit_refused(line));
    world = open_test_begin("CONNECT form.test.example:443 HTTP/1.1\r\n\r\n");
    world->net.local_socket = -EMFILE;
    CHECK_EQ_I64(test, deskproxy_kit_serve(), DESKPROXY_NO_ANSWER);
    CHECK(test, deskproxy_kit_refused(line));
}

CTEST_SUITE("deskproxy_open", {"listed_host", open_listed_host}, {"closed_v4", open_closed_v4},
            {"closed_v6", open_closed_v6}, {"mixed_addresses", open_mixed_addresses},
            {"second_address", open_second_address}, {"unknown_name", open_unknown_name},
            {"no_answer", open_no_answer}, {"connect_time_limit", open_connect_time_limit},
            {"late_connect", open_late_connect}, {"no_socket", open_no_socket}, {"number_as_name", open_number_as_name},
            {"test_host_plain", open_test_host_plain}, {"test_host_connect", open_test_host_connect},
            {"test_host_gone", open_test_host_gone})
