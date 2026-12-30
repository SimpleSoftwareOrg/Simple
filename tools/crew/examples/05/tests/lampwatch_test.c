#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "tools/crew/examples/02/lamp_catalog.h"
#include "tools/crew/examples/05/lampwatch.h"

enum { MICROS = 1000000, STEP_BYTES = 1024 };

static evtest_kit kit;
static lampwatch_wait wait_state;
static _Alignas(8) unsigned char area[4096];
static _Alignas(8) unsigned char journal[16384];
static const ev_instance instances[] = {{.module = &lampwatch_module, .state = &wait_state, .state_bytes = sizeof wait_state}};
static const ev_subsystem subsystem = {.name = "lamp", .catalog = &lamp_catalog, .instances = instances, .instance_count = 1};
static const ev_kind_ref inputs[] = {{.kind = LAMP_TURNED, .entry = &lamp_turned_entry}, {.kind = LAMP_CLOCK_TICK, .entry = &clock_tick_entry}};

static bool open_kit(void) {
    evtest_config config = {.system_name = "example", .subsystem = &subsystem, .module = "lamp.watch", .area = area, .area_bytes = sizeof area};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal, .step_bytes = STEP_BYTES, .inputs = inputs, .input_count = 2};
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

static bool turn_stamped(int64_t time_us) {
    lamp_turned turned = {.lamp = 1, .state = LAMP_ON};
    evtest_event event = {.kind = LAMP_TURNED, .len = sizeof turned, .payload = &turned, .time_us = time_us};
    return evtest_kit_step(&kit, &event) == EVTEST_OK;
}

static bool turn_at(int64_t second) {
    return turn_stamped(second * MICROS);
}

static bool tick_at(int64_t time_us, uint32_t at_s) {
    clock_tick tick = {.at_s = at_s};
    evtest_event event = {.kind = LAMP_CLOCK_TICK, .len = sizeof tick, .payload = &tick, .time_us = time_us};
    return evtest_kit_step(&kit, &event) == EVTEST_OK;
}

static bool asks_for(uint32_t after_s, uint32_t from_s) {
    clock_wake wake = {.after_s = after_s, .from_s = from_s};
    return evtest_only_output(&kit.bench, &(evtest_expect){.kind = LAMP_CLOCK_WAKE, .len = sizeof wake, .payload = &wake});
}

static bool says_quiet(void) {
    lamp_quiet quiet = {.after_s = 600};
    return evtest_only_output(&kit.bench, &(evtest_expect){.kind = LAMP_QUIET, .len = sizeof quiet, .payload = &quiet});
}

static bool says_nothing(void) {
    return evtest_output_count(&kit.bench) == 0;
}

static void t_quiet_comes_at_exactly_six_hundred_seconds_and_once(ctest_t *test) {
    CHECK(test, open_kit() && turn_at(1000) && asks_for(600, 0));
    CHECK(test, tick_at(1599999999, 1599) && asks_for(1, 1599));
    CHECK(test, tick_at(1600000000, 1600) && says_quiet());
    CHECK(test, tick_at(2600000000, 2600) && says_nothing());
}

static void t_a_new_turn_begins_the_wait_again(ctest_t *test) {
    CHECK(test, open_kit() && turn_at(1000) && asks_for(600, 0));
    CHECK(test, turn_at(1400) && says_nothing());
    CHECK(test, tick_at(1600000000, 1600) && asks_for(400, 1600));
    CHECK(test, tick_at(2000000000, 2000) && says_quiet());
}

static void t_a_turn_after_the_quiet_asks_again(ctest_t *test) {
    CHECK(test, open_kit() && turn_at(1000) && asks_for(600, 0));
    CHECK(test, tick_at(1600000000, 1600) && says_quiet());
    CHECK(test, turn_at(3000) && asks_for(600, 0));
    CHECK(test, tick_at(3600000000, 3600) && says_quiet());
}

static void t_a_restart_in_the_wait_does_not_lose_it(ctest_t *test) {
    CHECK(test, open_kit() && turn_at(1000) && asks_for(600, 0));
    CHECK_EQ_I64(test, evtest_kit_start(&kit, 2, 1200000000), EVTEST_OK);
    CHECK(test, asks_for(400, 0));
    CHECK_EQ_I64(test, evtest_kit_start(&kit, 3, 5000000000), EVTEST_OK);
    CHECK(test, asks_for(1, 0));
    CHECK(test, tick_at(5001000000, 5001) && says_quiet());
}

static void t_without_a_clock_the_wait_goes_on(ctest_t *test) {
    CHECK(test, open_kit() && turn_at(1000) && asks_for(600, 0));
    CHECK(test, tick_at(INT64_MIN, 1600) && asks_for(60, 1600));
    CHECK_EQ_I64(test, evtest_kit_start(&kit, 2, INT64_MIN), EVTEST_OK);
    CHECK(test, asks_for(60, 0));
    CHECK(test, tick_at(1660000000, 1660) && says_quiet());
}

static void t_a_turn_without_a_time_ends_the_wait(ctest_t *test) {
    CHECK(test, open_kit() && turn_at(1000) && asks_for(600, 0));
    CHECK(test, turn_stamped(INT64_MIN) && says_nothing());
    CHECK(test, tick_at(1600000000, 1600) && says_nothing());
    CHECK(test, turn_at(3000) && asks_for(600, 0));
}

static void t_a_start_forgets_the_wake_from_before(ctest_t *test) {
    CHECK(test, open_kit() && turn_at(1000) && asks_for(600, 0));
    CHECK(test, turn_stamped(INT64_MIN) && says_nothing());
    CHECK_EQ_I64(test, evtest_kit_start(&kit, 2, 1200000000), EVTEST_OK);
    CHECK(test, says_nothing());
    CHECK(test, turn_at(1300) && asks_for(600, 0));
}

static void t_a_clock_set_back_before_the_turn_ends_the_wait(ctest_t *test) {
    CHECK(test, open_kit() && turn_at(1000) && asks_for(600, 0));
    CHECK(test, tick_at(999000000, 999) && says_quiet());
}

CTEST_SUITE("lampwatch",
            {"quiet_comes_at_exactly_six_hundred_seconds_and_once", t_quiet_comes_at_exactly_six_hundred_seconds_and_once},
            {"a_new_turn_begins_the_wait_again", t_a_new_turn_begins_the_wait_again},
            {"a_turn_after_the_quiet_asks_again", t_a_turn_after_the_quiet_asks_again},
            {"a_restart_in_the_wait_does_not_lose_it", t_a_restart_in_the_wait_does_not_lose_it},
            {"without_a_clock_the_wait_goes_on", t_without_a_clock_the_wait_goes_on},
            {"a_turn_without_a_time_ends_the_wait", t_a_turn_without_a_time_ends_the_wait},
            {"a_start_forgets_the_wake_from_before", t_a_start_forgets_the_wake_from_before},
            {"a_clock_set_back_before_the_turn_ends_the_wait", t_a_clock_set_back_before_the_turn_ends_the_wait})
