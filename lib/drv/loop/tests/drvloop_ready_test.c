#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/loop/tests/fixture.h"

enum { READY_DESCRIPTOR = 300, READY_IDLE_MS = 400 };

typedef struct ready_script {
    uint32_t calls;
} ready_script;

typedef struct ready_fake {
    uint32_t turn_count;
    uint32_t seen_count;
    uint8_t seen_ready;
    drv_turn last_turn;
} ready_fake;

static ready_fake ready_driver_state;
static ready_script ready_script_state;

static bool ready_take(void *self, const evhost_delivery *delivery) {
    (void)self;
    (void)delivery;
    return true;
}

static uint32_t ready_idle(const void *self) {
    (void)self;
    return READY_IDLE_MS;
}

static bool ready_busy(const void *self) {
    (void)self;
    return false;
}

static void ready_turn(void *self, const drv_turn *turn) {
    ready_fake *fake = self;
    fake->turn_count++;
    fake->last_turn = *turn;
    fake->seen_count = turn->watch_count;
    fake->seen_ready = 0;
    if (turn->watch_count > 0 && turn->watches != NULL) fake->seen_ready = turn->watches[0].ready;
}

static uint32_t ready_report(const void *self, drv_watch *watches, uint32_t capacity) {
    (void)self;
    if (capacity < 1) return 0;
    watches[0].descriptor = READY_DESCRIPTOR;
    watches[0].interest = DRV_WATCH_READ;
    return 1;
}

static void ready_wait(void *context, drv_watch *watches, uint32_t count, uint32_t timeout_ms) {
    ready_script *script = context;
    script->calls++;
    if (script->calls == 1 && count > 0) watches[0].ready = DRV_WATCH_READ;
    fx_advance(timeout_ms);
}

static const drvloop_wait_ops ready_wait_ops = {.wait = ready_wait};

static const drv_ops ready_ops = {.take = ready_take, .idle_ms = ready_idle, .turn = ready_turn,
                                  .busy = ready_busy, .report = ready_report};

static bool open_ready_loop(void) {
    drv ports[1];
    drvloop_config config;
    loop_fx_reset();
    memset(&ready_script_state, 0, sizeof ready_script_state);
    memset(&ready_driver_state, 0, sizeof ready_driver_state);
    config = fx_loop_config();
    ports[0] = (drv){.self = &ready_driver_state, .ops = &ready_ops, .inlet = NULL, .watch_max = 1};
    config.drivers = ports;
    config.driver_count = 1;
    config.bindings = NULL;
    config.binding_count = 0;
    config.wait = (drvloop_wait_port){.context = &ready_script_state, .ops = &ready_wait_ops};
    if (!drvloop_init(&fx_loop, &config)) return false;
    return fx_reopen();
}

static void t_a_report_that_leaves_ready_alone_sees_it_cleared(ctest_t *test) {
    CHECK(test, open_ready_loop());
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK_EQ_U64(test, ready_script_state.calls, 1);
    CHECK_EQ_U64(test, ready_driver_state.seen_count, 1);
    CHECK_EQ_U64(test, ready_driver_state.seen_ready, DRV_WATCH_READ);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK_EQ_U64(test, ready_script_state.calls, 2);
    CHECK_EQ_U64(test, ready_driver_state.turn_count, 2);
    CHECK_EQ_U64(test, ready_driver_state.seen_count, 1);
    CHECK_EQ_I64(test, ready_driver_state.last_turn.watches[0].descriptor, READY_DESCRIPTOR);
    CHECK_EQ_U64(test, ready_driver_state.seen_ready, 0);
    CHECK_EQ_U64(test, ready_driver_state.last_turn.watches[0].ready, 0);
}

static void t_a_wait_table_without_its_function_is_refused(ctest_t *test) {
    static const drvloop_wait_ops empty_ops = {.wait = NULL};
    drvloop_config config;
    loop_fx_reset();
    config = fx_loop_config();
    config.wait = (drvloop_wait_port){.context = &ready_script_state, .ops = &empty_ops};
    CHECK(test, !drvloop_init(&fx_loop, &config));
    config.wait.ops = &ready_wait_ops;
    CHECK(test, drvloop_init(&fx_loop, &config));
}

CTEST_SUITE("drvloop_ready",
            {"a_report_that_leaves_ready_alone_sees_it_cleared", t_a_report_that_leaves_ready_alone_sees_it_cleared},
            {"a_wait_table_without_its_function_is_refused", t_a_wait_table_without_its_function_is_refused})
