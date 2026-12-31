#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/socket/tests/fixture.h"

enum { CUT = 20, PART = 300 };

static char text[1024];
static sock parked;

static void started(ctest_t *test) {
    socket_kit_reset();
    CHECK(test, socket_kit_start());
}

static net_conn *half_sent(uint32_t len) {
    net_conn *conn = net_arrive(socket_kit_now());
    net_give_at(conn, socket_kit_now(), text, len - CUT);
    return conn;
}

static bool rests(void) {
    drv port = sock_driver(&kit_sock);
    return port.ops->rests(port.self);
}

static void exchange(ctest_t *test) {
    sock_config config = socket_kit_config();
    memcpy(&parked, &kit_sock, sizeof parked);
    CHECK(test, sock_init(&kit_sock, &config));
    sock_take_over(&kit_sock, &parked);
}

static void t_a_request_that_is_half_read_goes_on_in_the_next_driver(ctest_t *test) {
    uint32_t len = socket_kit_request('A', PART, text, sizeof text);
    net_conn *conn;
    started(test);
    conn = half_sent(len);
    CHECK_EQ_U64(test, kit_turns(1), 1);
    CHECK(test, conn->accepted && rests());
    exchange(test);
    CHECK(test, !conn->closed);
    net_give_at(conn, socket_kit_now(), text + len - CUT, CUT);
    CHECK_EQ_U64(test, kit_turns(6), 6);
    CHECK(test, kit_answer_is(conn, 1, PART));
    CHECK_EQ_U64(test, kit_front.received, 1);
}

static void t_nothing_is_left_behind_in_the_old_driver(ctest_t *test) {
    static const sock nothing;
    uint32_t len = socket_kit_request('A', PART, text, sizeof text);
    started(test);
    (void)half_sent(len);
    CHECK_EQ_U64(test, kit_turns(1), 1);
    exchange(test);
    CHECK(test, memcmp(&parked, &nothing, sizeof parked) == 0);
}

static void t_a_request_without_its_answer_is_no_rest(ctest_t *test) {
    net_conn *conn;
    started(test);
    CHECK(test, rests());
    conn = kit_client_plan('S', PART);
    CHECK_EQ_U64(test, kit_turns(2), 2);
    CHECK_EQ_U64(test, kit_front.received, 1);
    CHECK(test, !conn->closed && !rests());
}

CTEST_SUITE("socket_over", {"a_request_that_is_half_read_goes_on_in_the_next_driver", t_a_request_that_is_half_read_goes_on_in_the_next_driver},
            {"nothing_is_left_behind_in_the_old_driver", t_nothing_is_left_behind_in_the_old_driver},
            {"a_request_without_its_answer_is_no_rest", t_a_request_without_its_answer_is_no_rest})
