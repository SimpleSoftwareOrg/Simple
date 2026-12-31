#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/loop/tests/fixture.h"

enum {
    WAIT_DRIVERS = 2,
    WAIT_EVENTS = 8,
    WAIT_ENTRIES = DRVLOOP_WATCHES + 1,
    WATCH_FIRST_DESCRIPTOR = 100,
    WATCH_SECOND_DESCRIPTOR = 200,
    REPORT_LOG = 64,
    IDLE_TURNS = 6
};

typedef struct watch_event {
    uint64_t at_ms;
    int32_t descriptor;
    uint8_t ready;
    bool spent;
} watch_event;

typedef struct wait_script {
    watch_event events[WAIT_EVENTS];
    uint32_t event_count;
    uint32_t calls;
    uint32_t idle_returns;
    uint32_t last_count;
    uint32_t last_timeout;
    int32_t last_descriptors[WAIT_ENTRIES];
    uint8_t last_interests[WAIT_ENTRIES];
    bool spurious;
} wait_script;

typedef struct watch_fake {
    uint8_t number;
    int32_t first_descriptor;
    uint8_t first_interest;
    uint32_t wanted;
    uint32_t declared;
    uint32_t idle_ms;
    uint32_t turn_count;
    uint32_t seen_count;
    uint32_t last_ready;
    drv_turn last_turn;
    drv_watch seen[WAIT_ENTRIES];
} watch_fake;

static watch_fake wait_fakes[WAIT_DRIVERS];
static wait_script wait_script_state;
static uint8_t report_log[REPORT_LOG];
static uint32_t report_log_count;

static void reset_wait_fakes(void) {
    memset(wait_fakes, 0, sizeof wait_fakes);
    memset(report_log, 0, sizeof report_log);
    report_log_count = 0;
    wait_fakes[0].number = 0;
    wait_fakes[0].first_descriptor = WATCH_FIRST_DESCRIPTOR;
    wait_fakes[0].first_interest = DRV_WATCH_READ;
    wait_fakes[0].wanted = 1;
    wait_fakes[0].declared = 1;
    wait_fakes[0].idle_ms = 400;
    wait_fakes[1].number = 1;
    wait_fakes[1].first_descriptor = WATCH_SECOND_DESCRIPTOR;
    wait_fakes[1].first_interest = DRV_WATCH_WRITE;
    wait_fakes[1].wanted = 1;
    wait_fakes[1].declared = 1;
    wait_fakes[1].idle_ms = 700;
}

static bool probe_take(void *self, const evhost_delivery *delivery) {
    (void)self;
    (void)delivery;
    return true;
}

static uint32_t probe_idle(const void *self) {
    const watch_fake *fake = self;
    return fake->idle_ms;
}

static bool probe_busy(const void *self) {
    (void)self;
    return false;
}

static void probe_turn(void *self, const drv_turn *turn) {
    watch_fake *fake = self;
    fake->last_turn = *turn;
    fake->turn_count++;
    fake->seen_count = turn->watch_count;
    fake->last_ready = 0;
    for (uint32_t index = 0; index < turn->watch_count && index < WAIT_ENTRIES; index++) {
        fake->seen[index] = turn->watches[index];
        if (turn->watches[index].ready != 0) fake->last_ready++;
    }
}

static uint32_t probe_report(const void *self, drv_watch *watches, uint32_t capacity) {
    const watch_fake *fake = self;
    uint32_t written = fake->wanted < capacity ? fake->wanted : capacity;
    int32_t descriptor = fake->first_descriptor;
    if (report_log_count < REPORT_LOG) report_log[report_log_count++] = fake->number;
    for (uint32_t row = 0; row < written; row++, descriptor++) {
        watches[row].descriptor = descriptor;
        watches[row].interest = (uint8_t)(((uint32_t)fake->first_interest - 1u + row) % 3u + 1u);
        watches[row].ready = 0;
        watches[row].reserved[0] = 0;
        watches[row].reserved[1] = 0;
    }
    return fake->wanted;
}

static const drv_ops probe_ops = {.take = probe_take, .idle_ms = probe_idle, .turn = probe_turn,
                                  .busy = probe_busy, .report = probe_report};

static drv probe_port(watch_fake *fake) {
    drv port = {.self = fake, .ops = &probe_ops, .inlet = NULL, .watch_max = fake->declared};
    return port;
}

static bool descriptor_watched(const drv_watch *watches, uint32_t count, int32_t descriptor) {
    for (uint32_t index = 0; index < count; index++) {
        if (watches[index].descriptor == descriptor) return true;
    }
    return false;
}

static bool mark_due(wait_script *script, drv_watch *watches, uint32_t count) {
    uint64_t now = fx_mono();
    bool marked = false;
    for (uint32_t index = 0; index < script->event_count; index++) {
        watch_event *event = &script->events[index];
        if (event->spent || event->at_ms > now || !descriptor_watched(watches, count, event->descriptor)) continue;
        event->spent = true;
        for (uint32_t row = 0; row < count; row++) {
            if (watches[row].descriptor == event->descriptor) watches[row].ready |= event->ready;
        }
        marked = true;
    }
    return marked;
}

static bool next_due(const wait_script *script, const drv_watch *watches, uint32_t count, uint64_t *at_ms) {
    bool found = false;
    for (uint32_t index = 0; index < script->event_count; index++) {
        const watch_event *event = &script->events[index];
        if (event->spent || !descriptor_watched(watches, count, event->descriptor)) continue;
        if (!found || event->at_ms < *at_ms) {
            *at_ms = event->at_ms;
            found = true;
        }
    }
    return found;
}

static void record_wait(wait_script *script, const drv_watch *watches, uint32_t count, uint32_t timeout_ms) {
    script->calls++;
    script->last_count = count;
    script->last_timeout = timeout_ms;
    for (uint32_t index = 0; index < count && index < WAIT_ENTRIES; index++) {
        script->last_descriptors[index] = watches[index].descriptor;
        script->last_interests[index] = watches[index].interest;
    }
}

static void script_wait(void *context, drv_watch *watches, uint32_t count, uint32_t timeout_ms) {
    wait_script *script = context;
    uint64_t now = fx_mono();
    uint64_t deadline = now + timeout_ms;
    uint64_t next = 0;
    bool marked;
    record_wait(script, watches, count, timeout_ms);
    marked = mark_due(script, watches, count);
    if (!marked && script->spurious && timeout_ms > 0) {
        fx_advance(1);
        script->idle_returns++;
        return;
    }
    if (!marked && next_due(script, watches, count, &next) && next <= deadline) {
        if (next > now) fx_advance(next - now);
        marked = mark_due(script, watches, count);
    }
    if (!marked) fx_advance(timeout_ms);
}
static const drvloop_wait_ops script_wait_ops = {.wait = script_wait};

static void script_ready(wait_script *script, int32_t descriptor, uint64_t after_ms, uint8_t ready) {
    if (script->event_count >= WAIT_EVENTS) return;
    script->events[script->event_count].at_ms = fx_mono() + after_ms;
    script->events[script->event_count].descriptor = descriptor;
    script->events[script->event_count].ready = ready;
    script->events[script->event_count].spent = false;
    script->event_count++;
}

static bool open_watched_declared(uint32_t first_declared, uint32_t second_declared) {
    drv ports[WAIT_DRIVERS];
    drvloop_config config;
    loop_fx_reset();
    memset(&wait_script_state, 0, sizeof wait_script_state);
    reset_wait_fakes();
    wait_fakes[0].declared = first_declared;
    wait_fakes[1].declared = second_declared;
    config = fx_loop_config();
    for (uint8_t index = 0; index < WAIT_DRIVERS; index++) ports[index] = probe_port(&wait_fakes[index]);
    config.drivers = ports;
    config.driver_count = WAIT_DRIVERS;
    config.wait = (drvloop_wait_port){.context = &wait_script_state, .ops = &script_wait_ops};
    if (!drvloop_init(&fx_loop, &config)) return false;
    return fx_reopen();
}

static bool open_watched(void) {
    return open_watched_declared(1, 1);
}

static bool open_fixture_with_wait(void) {
    drvloop_config config;
    loop_fx_reset();
    memset(&wait_script_state, 0, sizeof wait_script_state);
    memset(report_log, 0, sizeof report_log);
    report_log_count = 0;
    config = fx_loop_config();
    config.wait = (drvloop_wait_port){.context = &wait_script_state, .ops = &script_wait_ops};
    if (!drvloop_init(&fx_loop, &config)) return false;
    return fx_reopen();
}

static bool saw_interest(const uint8_t *interests, uint32_t count, uint8_t wanted) {
    for (uint32_t index = 0; index < count; index++) {
        if (interests[index] == wanted) return true;
    }
    return false;
}

static void t_idle_wait_passes_least_timeout_and_advances_it(ctest_t *test) {
    uint64_t started;
    CHECK(test, open_watched());
    started = fx_mono();
    for (uint32_t turn = 0; turn < IDLE_TURNS; turn++) CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK_EQ_U64(test, wait_script_state.calls, IDLE_TURNS);
    CHECK_EQ_U64(test, wait_script_state.idle_returns, 0);
    CHECK_EQ_U64(test, wait_script_state.last_timeout, 400);
    CHECK_EQ_U64(test, wait_script_state.last_count, WAIT_DRIVERS);
    CHECK_EQ_U64(test, fx_mono() - started, (uint64_t)IDLE_TURNS * 400u);
    CHECK_EQ_U64(test, wait_fakes[0].last_ready, 0);
    CHECK_EQ_U64(test, wait_fakes[1].last_ready, 0);
    CHECK_EQ_U64(test, wait_fakes[0].seen_count, 1);
    CHECK_EQ_I64(test, wait_fakes[0].seen[0].descriptor, WATCH_FIRST_DESCRIPTOR);
    CHECK_EQ_U64(test, wait_fakes[1].seen_count, 1);
    CHECK_EQ_I64(test, wait_fakes[1].seen[0].descriptor, WATCH_SECOND_DESCRIPTOR);
}

static void t_each_driver_is_woken_by_its_own_descriptor(ctest_t *test) {
    uint64_t started;
    CHECK(test, open_watched());
    started = fx_mono();
    script_ready(&wait_script_state, WATCH_FIRST_DESCRIPTOR, 150, DRV_WATCH_READ);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK_EQ_U64(test, wait_script_state.last_timeout, 400);
    CHECK_EQ_U64(test, wait_script_state.last_count, WAIT_DRIVERS);
    CHECK_EQ_I64(test, wait_script_state.last_descriptors[0], WATCH_FIRST_DESCRIPTOR);
    CHECK_EQ_I64(test, wait_script_state.last_descriptors[1], WATCH_SECOND_DESCRIPTOR);
    CHECK_EQ_U64(test, wait_script_state.last_interests[0], DRV_WATCH_READ);
    CHECK_EQ_U64(test, wait_script_state.last_interests[1], DRV_WATCH_WRITE);
    CHECK_EQ_U64(test, fx_mono() - started, 150);
    CHECK_EQ_U64(test, wait_fakes[1].seen_count, 1);
    CHECK_EQ_I64(test, wait_fakes[1].seen[0].descriptor, WATCH_SECOND_DESCRIPTOR);
    CHECK_EQ_U64(test, wait_fakes[1].last_ready, 0);
    script_ready(&wait_script_state, WATCH_SECOND_DESCRIPTOR, 50, DRV_WATCH_WRITE);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK_EQ_U64(test, wait_fakes[0].seen_count, 1);
    CHECK_EQ_I64(test, wait_fakes[0].seen[0].descriptor, WATCH_FIRST_DESCRIPTOR);
    CHECK_EQ_U64(test, wait_fakes[0].last_ready, 1);
    CHECK_EQ_U64(test, wait_fakes[0].seen[0].ready, DRV_WATCH_READ);
    CHECK_EQ_U64(test, wait_fakes[1].seen_count, 1);
    CHECK_EQ_I64(test, wait_fakes[1].seen[0].descriptor, WATCH_SECOND_DESCRIPTOR);
    CHECK_EQ_U64(test, wait_fakes[1].last_ready, 1);
    CHECK_EQ_U64(test, wait_fakes[1].seen[0].ready, DRV_WATCH_WRITE);
    CHECK_EQ_U64(test, wait_fakes[1].last_turn.wait_ms, 0);
    CHECK_EQ_U64(test, wait_script_state.idle_returns, 0);
}

static void t_the_wait_set_holds_exactly_its_capacity(ctest_t *test) {
    CHECK(test, open_watched_declared(DRVLOOP_WATCHES / 2, DRVLOOP_WATCHES / 2));
    wait_fakes[0].wanted = DRVLOOP_WATCHES / 2;
    wait_fakes[1].wanted = DRVLOOP_WATCHES / 2;
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK_EQ_U64(test, wait_script_state.calls, 1);
    CHECK_EQ_U64(test, wait_script_state.last_count, DRVLOOP_WATCHES);
    CHECK_EQ_U64(test, wait_script_state.last_timeout, 400);
    CHECK_EQ_U64(test, wait_script_state.idle_returns, 0);
    CHECK_EQ_U64(test, report_log_count, WAIT_DRIVERS);
    CHECK_EQ_U64(test, report_log[0], 0);
    CHECK_EQ_U64(test, report_log[1], 1);
    CHECK_EQ_U64(test, wait_fakes[1].last_turn.watch_count, DRVLOOP_WATCHES / 2);
    CHECK_EQ_U64(test, wait_fakes[1].last_turn.wait_ms, 0);
    CHECK(test, saw_interest(wait_script_state.last_interests, wait_script_state.last_count, DRV_WATCH_READ));
    CHECK(test, saw_interest(wait_script_state.last_interests, wait_script_state.last_count, DRV_WATCH_WRITE));
    CHECK(test, saw_interest(wait_script_state.last_interests, wait_script_state.last_count, DRV_WATCH_BOTH));
}

static void t_a_spurious_wake_raises_the_idle_return_count(ctest_t *test) {
    uint64_t started;
    CHECK(test, open_watched());
    wait_script_state.spurious = true;
    started = fx_mono();
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK_EQ_U64(test, wait_script_state.calls, 1);
    CHECK_EQ_U64(test, wait_script_state.last_timeout, 400);
    CHECK_EQ_U64(test, wait_script_state.idle_returns, 1);
    CHECK_EQ_U64(test, fx_mono() - started, 1);
}

static void t_two_turns_at_declared_max_keep_every_entry(ctest_t *test) {
    CHECK(test, open_watched_declared(DRVLOOP_WATCHES / 2, DRVLOOP_WATCHES / 2));
    wait_fakes[0].wanted = DRVLOOP_WATCHES / 2;
    wait_fakes[1].wanted = DRVLOOP_WATCHES / 2;
    for (uint32_t turn = 0; turn < 2; turn++) {
        CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
        CHECK_EQ_U64(test, wait_script_state.calls, turn + 1);
        CHECK_EQ_U64(test, wait_script_state.last_count, DRVLOOP_WATCHES);
        CHECK_EQ_U64(test, wait_script_state.last_timeout, 400);
        CHECK_EQ_I64(test, wait_script_state.last_descriptors[0], WATCH_FIRST_DESCRIPTOR);
        CHECK_EQ_I64(test, wait_script_state.last_descriptors[DRVLOOP_WATCHES / 2 - 1u],
                     WATCH_FIRST_DESCRIPTOR + DRVLOOP_WATCHES / 2 - 1);
        CHECK_EQ_I64(test, wait_script_state.last_descriptors[DRVLOOP_WATCHES / 2], WATCH_SECOND_DESCRIPTOR);
        CHECK_EQ_I64(test, wait_script_state.last_descriptors[DRVLOOP_WATCHES - 1u],
                     WATCH_SECOND_DESCRIPTOR + DRVLOOP_WATCHES / 2 - 1);
        CHECK_EQ_U64(test, wait_fakes[1].seen_count, DRVLOOP_WATCHES / 2);
        CHECK_EQ_I64(test, wait_fakes[1].seen[0].descriptor, WATCH_SECOND_DESCRIPTOR);
        CHECK_EQ_I64(test, wait_fakes[1].seen[DRVLOOP_WATCHES / 2 - 1u].descriptor,
                     WATCH_SECOND_DESCRIPTOR + DRVLOOP_WATCHES / 2 - 1);
    }
    CHECK_EQ_U64(test, wait_fakes[0].seen_count, DRVLOOP_WATCHES / 2);
    CHECK_EQ_I64(test, wait_fakes[0].seen[0].descriptor, WATCH_FIRST_DESCRIPTOR);
    CHECK_EQ_I64(test, wait_fakes[0].seen[DRVLOOP_WATCHES / 2 - 1u].descriptor,
                 WATCH_FIRST_DESCRIPTOR + DRVLOOP_WATCHES / 2 - 1);
    CHECK_EQ_U64(test, fx_loop.watch_overflows, 0);
}

static void t_declared_room_leaves_no_gap_for_the_wait_port(ctest_t *test) {
    CHECK(test, open_watched_declared(DRVLOOP_WATCHES / 2, DRVLOOP_WATCHES / 2));
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK_EQ_U64(test, wait_script_state.calls, 1);
    CHECK_EQ_U64(test, wait_script_state.last_count, WAIT_DRIVERS);
    CHECK_EQ_I64(test, wait_script_state.last_descriptors[0], WATCH_FIRST_DESCRIPTOR);
    CHECK_EQ_I64(test, wait_script_state.last_descriptors[1], WATCH_SECOND_DESCRIPTOR);
    CHECK_EQ_U64(test, wait_fakes[1].seen_count, 1);
    CHECK_EQ_I64(test, wait_fakes[1].seen[0].descriptor, WATCH_SECOND_DESCRIPTOR);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK_EQ_U64(test, wait_fakes[0].seen_count, 1);
    CHECK_EQ_I64(test, wait_fakes[0].seen[0].descriptor, WATCH_FIRST_DESCRIPTOR);
}

static void t_a_report_past_its_declaration_waits_zero(ctest_t *test) {
    uint64_t started;
    CHECK(test, open_watched());
    wait_fakes[1].declared = 1;
    wait_fakes[1].wanted = 2;
    started = fx_mono();
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK_EQ_U64(test, wait_script_state.calls, 1);
    CHECK_EQ_U64(test, wait_script_state.last_count, WAIT_DRIVERS);
    CHECK_EQ_U64(test, wait_script_state.last_timeout, 0);
    CHECK_EQ_U64(test, fx_mono() - started, 0);
    CHECK_EQ_U64(test, fx_loop.watch_overflows, 1);
    CHECK_EQ_U64(test, wait_fakes[1].last_turn.watch_count, 1);
    CHECK_EQ_I64(test, wait_fakes[1].last_turn.watches[0].descriptor, WATCH_SECOND_DESCRIPTOR);
    CHECK_EQ_U64(test, wait_fakes[1].last_turn.wait_ms, 0);
    CHECK(test, open_watched_declared(0, 0));
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK_EQ_U64(test, wait_script_state.calls, 0);
    CHECK_EQ_U64(test, fx_loop.watch_overflows, 2);
    CHECK_EQ_U64(test, wait_fakes[1].last_turn.wait_ms, 0);
}

static void t_a_both_watch_learns_write_only_when_the_port_says_so(ctest_t *test) {
    CHECK(test, open_watched());
    wait_fakes[1].first_interest = DRV_WATCH_BOTH;
    script_ready(&wait_script_state, WATCH_SECOND_DESCRIPTOR, 100, DRV_WATCH_WRITE);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK_EQ_U64(test, wait_fakes[1].seen_count, 1);
    CHECK_EQ_U64(test, wait_fakes[1].seen[0].interest, DRV_WATCH_BOTH);
    CHECK_EQ_U64(test, wait_fakes[1].seen[0].ready, DRV_WATCH_WRITE);
    CHECK_EQ_U64(test, wait_fakes[1].last_ready, 1);
}

static bool init_declared_wait(uint32_t first_max, uint32_t second_max) {
    drv ports[WAIT_DRIVERS];
    drvloop_config config;
    loop_fx_reset();
    reset_wait_fakes();
    wait_fakes[0].declared = first_max;
    wait_fakes[1].declared = second_max;
    config = fx_loop_config();
    for (uint8_t index = 0; index < WAIT_DRIVERS; index++) ports[index] = probe_port(&wait_fakes[index]);
    config.drivers = ports;
    config.driver_count = WAIT_DRIVERS;
    config.wait = (drvloop_wait_port){.context = &wait_script_state, .ops = &script_wait_ops};
    return drvloop_init(&fx_loop, &config);
}

static void t_watch_declarations_over_capacity_are_refused(ctest_t *test) {
    CHECK(test, !init_declared_wait(DRVLOOP_WATCHES / 2 + 1u, DRVLOOP_WATCHES / 2));
    CHECK(test, init_declared_wait(DRVLOOP_WATCHES / 2, DRVLOOP_WATCHES / 2));
}

static void t_a_driver_without_report_cannot_declare_watches(ctest_t *test) {
    drv ports[WAIT_DRIVERS];
    drvloop_config config;
    loop_fx_reset();
    reset_wait_fakes();
    config = fx_loop_config();
    for (uint8_t index = 0; index < WAIT_DRIVERS; index++) ports[index] = fake_port(&fake_drivers[index]);
    config.drivers = ports;
    config.driver_count = WAIT_DRIVERS;
    config.wait = (drvloop_wait_port){.context = &wait_script_state, .ops = &script_wait_ops};
    ports[0].watch_max = 1;
    CHECK(test, !drvloop_init(&fx_loop, &config));
    ports[0].watch_max = 0;
    CHECK(test, drvloop_init(&fx_loop, &config));
}

static bool init_wait_config(bool reporting, bool port_context, bool port_function) {
    drv ports[WAIT_DRIVERS];
    drvloop_config config;
    loop_fx_reset();
    reset_wait_fakes();
    config = fx_loop_config();
    for (uint8_t index = 0; index < WAIT_DRIVERS; index++) {
        ports[index] = reporting ? probe_port(&wait_fakes[index]) : fake_port(&fake_drivers[index]);
    }
    config.drivers = ports;
    config.driver_count = WAIT_DRIVERS;
    config.wait.context = port_context ? &wait_script_state : NULL;
    config.wait.ops = port_function ? &script_wait_ops : NULL;
    return drvloop_init(&fx_loop, &config);
}

static void t_a_reporting_driver_needs_a_wait_port(ctest_t *test) {
    CHECK(test, !init_wait_config(true, false, false));
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_ARG);
}

static void t_a_wait_port_without_its_function_is_refused(ctest_t *test) {
    CHECK(test, !init_wait_config(false, true, false));
    CHECK(test, init_wait_config(false, false, false));
    CHECK(test, init_wait_config(true, false, true));
}

static void t_no_reporting_driver_calls_no_wait_port(ctest_t *test) {
    CHECK(test, open_fixture_with_wait());
    fake_drivers[0].idle_ms = 700;
    fake_drivers[1].idle_ms = 400;
    for (uint32_t turn = 0; turn < 3; turn++) CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK_EQ_U64(test, wait_script_state.calls, 0);
    CHECK_EQ_U64(test, fake_drivers[1].turns[0].wait_ms, 400);
    CHECK_EQ_U64(test, fake_drivers[1].turns[2].wait_ms, 400);
    fake_drivers[0].spin = true;
    fake_drivers[0].spin_left = UINT32_MAX;
    fake_script(&fake_drivers[0], TOCK, ACT_LEFT, 1);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK(test, fx_loop.work_left);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK_EQ_U64(test, wait_script_state.calls, 0);
    CHECK_EQ_U64(test, fake_drivers[1].turns[4].wait_ms, 0);
}

static void t_a_reporting_driver_with_no_entries_calls_no_wait_port(ctest_t *test) {
    CHECK(test, open_watched());
    wait_fakes[0].wanted = 0;
    wait_fakes[1].wanted = 0;
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK_EQ_U64(test, wait_script_state.calls, 0);
    CHECK_EQ_U64(test, wait_fakes[1].last_turn.wait_ms, 400);
    CHECK_EQ_U64(test, wait_fakes[0].last_turn.wait_ms, 0);
    CHECK_EQ_U64(test, wait_fakes[1].last_turn.watch_count, 0);
}

CTEST_SUITE("drvloop_wait",
            {"idle_wait_passes_least_timeout_and_advances_it", t_idle_wait_passes_least_timeout_and_advances_it},
            {"a_spurious_wake_raises_the_idle_return_count", t_a_spurious_wake_raises_the_idle_return_count},
            {"each_driver_is_woken_by_its_own_descriptor", t_each_driver_is_woken_by_its_own_descriptor},
            {"the_wait_set_holds_exactly_its_capacity", t_the_wait_set_holds_exactly_its_capacity},
            {"two_turns_at_declared_max_keep_every_entry", t_two_turns_at_declared_max_keep_every_entry},
            {"declared_room_leaves_no_gap_for_the_wait_port", t_declared_room_leaves_no_gap_for_the_wait_port},
            {"a_report_past_its_declaration_waits_zero", t_a_report_past_its_declaration_waits_zero},
            {"a_both_watch_learns_write_only_when_the_port_says_so",
             t_a_both_watch_learns_write_only_when_the_port_says_so},
            {"watch_declarations_over_capacity_are_refused", t_watch_declarations_over_capacity_are_refused},
            {"a_driver_without_report_cannot_declare_watches", t_a_driver_without_report_cannot_declare_watches},
            {"a_reporting_driver_needs_a_wait_port", t_a_reporting_driver_needs_a_wait_port},
            {"a_wait_port_without_its_function_is_refused", t_a_wait_port_without_its_function_is_refused},
            {"no_reporting_driver_calls_no_wait_port", t_no_reporting_driver_calls_no_wait_port},
            {"a_reporting_driver_with_no_entries_calls_no_wait_port", t_a_reporting_driver_with_no_entries_calls_no_wait_port})
