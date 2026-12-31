#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/uistream/uistream.h"
#include "lib/sim/hostsim/hostsim_unix.h"

enum { KIND_OPENED = EV_SCOPE_KINDS + 4, KIND_ACTION = EV_SCOPE_KINDS + 5, KIND_CLOSED = EV_SCOPE_KINDS + 6, START_MS = 1000 };

static const char PATH[] = "/run/sim/ui.sock";

static hostsim_unix twin;
static uistream stream;
static evhost host;
static uint32_t asks;

static void count_ask(void *context, uistream_ask *ask) {
    (void)context;
    (void)ask;
    asks++;
}

static const uistream_screens_ops count_ops = {.ask = count_ask};

static uint64_t twin_ms(void *context) {
    return hostsim_unix_now(context);
}

static const ports_clock_ops_t twin_clock = {.now_ms = twin_ms};

static uistream_config fresh_config(void) {
    hostsim_unix_init(&twin, START_MS);
    asks = 0;
    return (uistream_config){.host = &host, .mono = {.ops = &twin_clock, .ctx = &twin}, .sys = hostsim_unix_table(),
                             .sys_ctx = &twin, .path = PATH, .mode = 0600,
                             .kinds = {.system = 0, .opened = KIND_OPENED, .action = KIND_ACTION, .closed = KIND_CLOSED},
                             .selector = "desk.view", .screens = {.context = NULL, .ops = &count_ops}};
}

static void expect_refused(ctest_t *test, const uistream_config *config) {
    CHECK(test, !uistream_init(&stream, config));
    CHECK(test, !twin.listening);
}

static void t_listens_at_path_with_mode(ctest_t *test) {
    uistream_config config = fresh_config();
    CHECK(test, uistream_init(&stream, &config));
    CHECK(test, twin.listening && twin.bound && twin.mode == 0600);
    CHECK_EQ_STR(test, twin.path, PATH);
}

static void t_refuses_missing_parts(ctest_t *test) {
    uistream_config good = fresh_config();
    uistream_config config = good;
    CHECK(test, !uistream_init(NULL, &good));
    expect_refused(test, NULL);
    config.host = NULL;
    expect_refused(test, &config);
    config = good;
    config.sys = NULL;
    expect_refused(test, &config);
    config = good;
    config.path = NULL;
    expect_refused(test, &config);
    config = good;
    config.selector = NULL;
    expect_refused(test, &config);
    config = good;
    config.mono.ops = NULL;
    expect_refused(test, &config);
    config = good;
    config.screens.ops = NULL;
    expect_refused(test, &config);
}

static void t_refuses_bad_kinds(ctest_t *test) {
    uistream_config good = fresh_config();
    uistream_config config = good;
    config.kinds.opened = EV_KIND_STARTED;
    expect_refused(test, &config);
    config = good;
    config.kinds.action = config.kinds.opened;
    expect_refused(test, &config);
    config = good;
    config.kinds.closed = config.kinds.action;
    expect_refused(test, &config);
    config = good;
    config.kinds.system = EV_MAX_SYSTEMS;
    expect_refused(test, &config);
}

static uistream_who nobody(void *context, uint32_t slot) {
    (void)context;
    (void)slot;
    return (uistream_who){.person = 0};
}

static void t_refuses_a_viewer_call_without_a_kind_of_its_own(ctest_t *test) {
    const uint32_t wrong[] = {0, KIND_OPENED, KIND_ACTION, KIND_CLOSED};
    uistream_config config = fresh_config();
    config.viewer.person = nobody;
    for (uint32_t index = 0; index < 4; index++) {
        config.kinds.viewer = wrong[index] & UINT16_MAX;
        expect_refused(test, &config);
    }
    config.kinds.viewer = KIND_CLOSED + 1;
    CHECK(test, uistream_init(&stream, &config));
}

static void t_refuses_live_socket(ctest_t *test) {
    uistream_config config = fresh_config();
    twin.live_elsewhere = true;
    CHECK(test, !uistream_init(&stream, &config));
}

static void t_replaces_stale_socket(ctest_t *test) {
    uistream_config config = fresh_config();
    twin.stale_socket = true;
    CHECK(test, uistream_init(&stream, &config));
    CHECK(test, twin.listening && !twin.stale_socket);
}

static void t_port_polls_and_takes_nothing(ctest_t *test) {
    uistream_config config = fresh_config();
    CHECK(test, uistream_init(&stream, &config));
    const drv port = uistream_driver(&stream);
    CHECK(test, port.self == &stream);
    CHECK_EQ_U64(test, port.ops->idle_ms(port.self), UISTREAM_POLL_MS);
    CHECK(test, !port.ops->busy(port.self));
    CHECK(test, port.ops->take(port.self, NULL));
    CHECK(test, port.inlet == NULL);
    CHECK_EQ_U64(test, uistream_inlet(&stream)->capacity, UISTREAM_EVENT_BYTES);
    CHECK(test, uistream_inlet(&stream)->host == &host);
}

static void t_turn_without_host_does_nothing(ctest_t *test) {
    uistream_config config = fresh_config();
    drv_turn turn = {.accept = true};
    uint32_t client;
    CHECK(test, uistream_init(&stream, &config));
    const drv port = uistream_driver(&stream);
    client = hostsim_unix_client_at(&twin, START_MS + 10, NULL, 0);
    hostsim_unix_advance(&twin, 20);
    port.ops->turn(port.self, &turn);
    CHECK_EQ_U64(test, asks, 0);
    CHECK(test, !hostsim_unix_client_of(&twin, client)->accepted);
}

static void t_null_arguments(ctest_t *test) {
    uistream_config config = fresh_config();
    CHECK(test, uistream_init(&stream, &config));
    const drv port = uistream_driver(&stream);
    CHECK(test, uistream_inlet(NULL) == NULL);
    CHECK(test, uistream_slot_of(NULL, 0) == NULL);
    CHECK(test, uistream_slot_of(&stream, UI_MAX_CONN) == NULL);
    CHECK(test, uistream_slot_of(&stream, 0) != NULL);
    port.ops->turn(port.self, NULL);
    CHECK_EQ_U64(test, asks, 0);
}

CTEST_SUITE("uistream_init",
            {"listens_at_path_with_mode", t_listens_at_path_with_mode},
            {"refuses_missing_parts", t_refuses_missing_parts},
            {"refuses_bad_kinds", t_refuses_bad_kinds},
            {"refuses_a_viewer_call_without_a_kind_of_its_own", t_refuses_a_viewer_call_without_a_kind_of_its_own},
            {"refuses_live_socket", t_refuses_live_socket},
            {"replaces_stale_socket", t_replaces_stale_socket},
            {"port_polls_and_takes_nothing", t_port_polls_and_takes_nothing},
            {"turn_without_host_does_nothing", t_turn_without_host_does_nothing},
            {"null_arguments", t_null_arguments})
