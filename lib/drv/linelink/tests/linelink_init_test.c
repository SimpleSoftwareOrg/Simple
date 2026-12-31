#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/linelink/tests/kit.h"

static linelink link;

static linelink_config fresh(void) {
    linelink_kit_reset();
    return linelink_kit_config();
}

static void expect_refused(ctest_t *test, const linelink_config *config) {
    CHECK(test, !linelink_init(&link, config));
    CHECK(test, !linelink_kit.net.listening);
    CHECK_EQ_U64(test, linelink_driver(&link).ops->idle_ms(&link), UINT32_MAX);
}

static void t_the_socket_is_for_its_own_user_only(ctest_t *test) {
    linelink_config config = fresh();
    CHECK(test, linelink_init(&link, &config));
    CHECK(test, linelink_kit.net.listening);
    CHECK_EQ_U64(test, linelink_kit.net.mode, 0600);
    CHECK_EQ_STR(test, linelink_kit.net.path, "/run/sim/line.sock");
}

static void t_a_missing_part_is_refused(ctest_t *test) {
    const linelink_config good = fresh();
    linelink_config config = good;
    CHECK(test, !linelink_init(NULL, &good));
    expect_refused(test, NULL);
    config.host = NULL;
    expect_refused(test, &config);
    config = good;
    config.clock.ops = NULL;
    expect_refused(test, &config);
    config = good;
    config.sys = NULL;
    expect_refused(test, &config);
    config = good;
    config.path = NULL;
    expect_refused(test, &config);
}

static void t_kinds_differ_and_are_no_runtime_kinds(ctest_t *test) {
    const linelink_config good = fresh();
    linelink_config config = good;
    config.kinds.refused = config.kinds.opened;
    expect_refused(test, &config);
    config = good;
    config.kinds.came = EV_KIND_STARTED;
    expect_refused(test, &config);
    config = good;
    config.kinds.system = EV_MAX_SYSTEMS;
    expect_refused(test, &config);
}

static void t_a_live_socket_is_left_alone_and_a_dead_one_replaced(ctest_t *test) {
    linelink_config config = fresh();
    linelink_kit.net.live_elsewhere = true;
    expect_refused(test, &config);
    config = fresh();
    linelink_kit.net.stale_socket = true;
    CHECK(test, linelink_init(&link, &config));
}

static void t_no_outlet_is_for_the_link(ctest_t *test) {
    const linelink_config config = fresh();
    const evhost_delivery delivery = {.system = 0};
    drv port;
    CHECK(test, linelink_init(&link, &config));
    port = linelink_driver(&link);
    CHECK(test, !port.ops->take(port.self, &delivery));
    CHECK(test, !port.ops->busy(port.self));
    CHECK_EQ_U64(test, port.ops->idle_ms(port.self), LINELINK_POLL_MS);
}

CTEST_SUITE("linelink_init",
            {"the_socket_is_for_its_own_user_only", t_the_socket_is_for_its_own_user_only},
            {"a_missing_part_is_refused", t_a_missing_part_is_refused},
            {"kinds_differ_and_are_no_runtime_kinds", t_kinds_differ_and_are_no_runtime_kinds},
            {"a_live_socket_is_left_alone_and_a_dead_one_replaced", t_a_live_socket_is_left_alone_and_a_dead_one_replaced},
            {"no_outlet_is_for_the_link", t_no_outlet_is_for_the_link})
