#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/root/tests/fixture_beat.h"

enum { WAKE_AFTER_S = 30 };

static const char REQUEST[] = "GET /mcp HTTP/1.1\r\nHost: 127.0.0.1\r\n\r\n";

static uint32_t due_seen;

static void watch_due(uint32_t turn) {
    uint32_t due = drvclock_due(&fx_memory.clock, 0);
    (void)turn;
    if (due != 0) due_seen = due;
}

static const fx_turn_ops watch_due_ops = {.on_turn = watch_due};

static void start_beat(void) {
    root_fx_reset();
    beat_use();
    due_seen = 0;
}

static void t_the_clock_driver_turns_in_slot_0(ctest_t *test) {
    start_beat();
    CHECK_EQ_I64(test, fx_serve(4), ROOT_EXIT_OK);
    CHECK_EQ_U64(test, ROOT_SLOT_CLOCK, 0);
    CHECK(test, fx_memory.wiring.drivers[ROOT_SLOT_CLOCK].inlet == &fx_memory.clock.inlet);
    CHECK_EQ_U64(test, ROOT_SLOT_SOCKET, ROOT_SLOTS - 1u);
    CHECK_EQ_U64(test, fx_memory.clock.config.binding_count, 1);
    CHECK_EQ_U64(test, fx_memory.clock.bindings[0].tick_kind, BEAT_TICK);
    CHECK_EQ_U64(test, fx_memory.clock.bindings[0].wake_kind, BEAT_WAKE);
    CHECK(test, beat_front.log.count > 0);
}

static void t_a_refusal_of_front_reaches_the_socket_and_the_clock(ctest_t *test) {
    start_beat();
    beat_refuses = true;
    beat_client(REQUEST);
    fx_on_turn = &watch_due_ops;
    CHECK_EQ_I64(test, fx_serve(12), ROOT_EXIT_OK);
    CHECK_EQ_U64(test, beat_bound(EV_KIND_STEP_REFUSED, ROOT_SLOT_SOCKET), 1);
    CHECK_EQ_U64(test, beat_bound(EV_KIND_STEP_REFUSED, ROOT_SLOT_CLOCK), 1);
    CHECK(test, strncmp(beat_client_answer.text, "HTTP/1.1 500", strlen("HTTP/1.1 500")) == 0);
    CHECK(test, due_seen != 0);
}

static void t_a_refusal_without_the_clock_binding_reaches_only_the_socket(ctest_t *test) {
    start_beat();
    fx_config.binding_count--;
    beat_refuses = true;
    beat_client(REQUEST);
    fx_on_turn = &watch_due_ops;
    CHECK_EQ_I64(test, fx_serve(12), ROOT_EXIT_OK);
    CHECK_EQ_U64(test, beat_bound(EV_KIND_STEP_REFUSED, ROOT_SLOT_CLOCK), 0);
    CHECK(test, strncmp(beat_client_answer.text, "HTTP/1.1 500", strlen("HTTP/1.1 500")) == 0);
    CHECK_EQ_U64(test, due_seen, 0);
}

static void t_a_wake_outlet_binds_to_the_clock(ctest_t *test) {
    start_beat();
    beat_wake_after = WAKE_AFTER_S;
    CHECK_EQ_I64(test, fx_serve(8), ROOT_EXIT_OK);
    CHECK_EQ_U64(test, beat_bound(BEAT_WAKE, ROOT_SLOT_CLOCK), 1);
    CHECK_EQ_U64(test, drvclock_last(&fx_memory.clock, 0), 0);
    CHECK_EQ_U64(test, drvclock_due(&fx_memory.clock, 0), WAKE_AFTER_S);
}

static void t_without_wakes_the_clock_ticks_once_and_has_nothing_due(ctest_t *test) {
    start_beat();
    CHECK_EQ_I64(test, fx_serve(8), ROOT_EXIT_OK);
    CHECK_EQ_U64(test, beat_front.log.count, 1);
    CHECK_EQ_U64(test, drvclock_due(&fx_memory.clock, 0), 0);
}

static void t_the_clock_ticks_once_unasked(ctest_t *test) {
    start_beat();
    beat_wake_after = WAKE_AFTER_S;
    CHECK_EQ_I64(test, fx_serve(8), ROOT_EXIT_OK);
    CHECK_EQ_U64(test, beat_front.log.count, 1);
    CHECK_EQ_U64(test, drvclock_last(&fx_memory.clock, 0), 0);
}

static void t_an_unbound_wake_outlet_stops_the_start(ctest_t *test) {
    start_beat();
    CHECK(test, fx_drop_binding(BEAT_WAKE));
    CHECK_EQ_I64(test, fx_serve(4), ROOT_EXIT_FAILED);
    CHECK(test, fx_said_error("demo: the outlet front 4097 has no driver"));
    CHECK(test, !fx_said("serving"));
    CHECK_EQ_U64(test, beat_front.log.count, 0);
}

static void t_a_wake_bound_to_another_driver_does_not_fit(ctest_t *test) {
    uint8_t drivers[] = {ROOT_DRIVER_DROP, ROOT_DRIVER_SOCKET, ROOT_DRIVER_CONSOLE};
    for (uint32_t index = 0; index < sizeof drivers; index++) {
        start_beat();
        fx_bindings[5].driver = drivers[index];
        CHECK_EQ_I64(test, fx_serve(4), ROOT_EXIT_FAILED);
        CHECK(test, fx_said_error("demo: the binding 0 4097 does not fit the application"));
        CHECK(test, !fx_data_has("events.raw"));
    }
}

static void t_a_tick_binding_to_a_kind_not_named_clock_tick_stops_the_start(ctest_t *test) {
    uint16_t kinds[] = {BEAT_CLOSED, BEAT_ISSUER, BEAT_RECEIVED, EV_KIND_STARTED, BEAT_TICK + 7u};
    for (uint32_t index = 0; index < sizeof kinds / sizeof kinds[0]; index++) {
        char line[96];
        start_beat();
        fx_bindings[4].kind = kinds[index];
        CHECK_EQ_I64(test, fx_serve(4), ROOT_EXIT_FAILED);
        (void)snprintf(line, sizeof line, "demo: the binding 0 %u does not fit the application", (unsigned)kinds[index]);
        CHECK(test, fx_said_error(line));
        CHECK(test, !fx_data_has("events.raw"));
        CHECK_EQ_U64(test, beat_front.log.count, 0);
    }
}

static void t_a_wake_without_its_tick_does_not_fit(ctest_t *test) {
    start_beat();
    CHECK(test, fx_drop_binding(BEAT_TICK));
    CHECK_EQ_I64(test, fx_serve(4), ROOT_EXIT_FAILED);
    CHECK(test, fx_said_error("demo: the binding 0 4097 does not fit the application"));
    CHECK(test, !fx_data_has("events.raw"));
}

static void t_a_refusal_to_the_clock_without_a_tick_does_not_fit(ctest_t *test) {
    start_beat();
    CHECK(test, fx_drop_binding(BEAT_WAKE));
    CHECK(test, fx_drop_binding(BEAT_TICK));
    CHECK_EQ_I64(test, fx_serve(4), ROOT_EXIT_FAILED);
    CHECK(test, fx_said_error("demo: the binding 0 0 does not fit the application"));
    CHECK(test, !fx_data_has("events.raw"));
}

static void t_a_second_tick_or_wake_of_one_subsystem_does_not_fit(ctest_t *test) {
    uint16_t kinds[] = {BEAT_TICK, BEAT_WAKE};
    for (uint32_t index = 0; index < sizeof kinds / sizeof kinds[0]; index++) {
        char line[96];
        start_beat();
        fx_bindings[fx_config.binding_count] = (root_binding){.system = FX_FRONT, .kind = kinds[index],
                                                              .driver = ROOT_DRIVER_CLOCK};
        fx_config.binding_count++;
        CHECK_EQ_I64(test, fx_serve(4), ROOT_EXIT_FAILED);
        (void)snprintf(line, sizeof line, "demo: the binding 0 %u does not fit the application", (unsigned)kinds[index]);
        CHECK(test, fx_said_error(line));
    }
}

CTEST_SUITE("root_clock",
            {"the_clock_ticks_once_unasked", t_the_clock_ticks_once_unasked},
            {"the_clock_driver_turns_in_slot_0", t_the_clock_driver_turns_in_slot_0},
            {"a_refusal_of_front_reaches_the_socket_and_the_clock", t_a_refusal_of_front_reaches_the_socket_and_the_clock},
            {"a_refusal_without_the_clock_binding_reaches_only_the_socket",
             t_a_refusal_without_the_clock_binding_reaches_only_the_socket},
            {"a_wake_outlet_binds_to_the_clock", t_a_wake_outlet_binds_to_the_clock},
            {"without_wakes_the_clock_ticks_once_and_has_nothing_due",
             t_without_wakes_the_clock_ticks_once_and_has_nothing_due},
            {"an_unbound_wake_outlet_stops_the_start", t_an_unbound_wake_outlet_stops_the_start},
            {"a_wake_bound_to_another_driver_does_not_fit", t_a_wake_bound_to_another_driver_does_not_fit},
            {"a_tick_binding_to_a_kind_not_named_clock_tick_stops_the_start",
             t_a_tick_binding_to_a_kind_not_named_clock_tick_stops_the_start},
            {"a_wake_without_its_tick_does_not_fit", t_a_wake_without_its_tick_does_not_fit},
            {"a_refusal_to_the_clock_without_a_tick_does_not_fit", t_a_refusal_to_the_clock_without_a_tick_does_not_fit},
            {"a_second_tick_or_wake_of_one_subsystem_does_not_fit", t_a_second_tick_or_wake_of_one_subsystem_does_not_fit})
