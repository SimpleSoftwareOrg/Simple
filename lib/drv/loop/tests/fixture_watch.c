#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/loop/tests/fixture.h"

turn_watch fx_watch;

static void watch_at_driver_turn(void) {
    fx_watch.checks++;
}

void watch_start(void) {
    memset(&fx_watch, 0, sizeof fx_watch);
    fake_turn_hook = watch_at_driver_turn;
}

drvloop_rc watch_turn(uint64_t step_ms) {
    drvloop_rc code = drvloop_turn(&fx_loop);
    uint64_t steps = step_total - fx_watch.steps_before;
    fx_watch.turns++;
    fx_watch.bounded += fx_loop.work_left ? 1u : 0u;
    if (steps > fx_watch.most_steps) fx_watch.most_steps = steps;
    fx_watch.steps_before = step_total;
    fx_advance(step_ms);
    return code;
}

drvloop_rc watch_turns(uint32_t count, uint64_t step_ms) {
    drvloop_rc code = DRVLOOP_OK;
    for (uint32_t index = 0; index < count && (code == DRVLOOP_OK || code == DRVLOOP_LOW_SPACE); index++) {
        code = watch_turn(step_ms);
    }
    return code;
}

bool loop_settled(void) {
    return !fx_loop.work_left && fx_loop.host_rc == EVHOST_IDLE;
}

bool drain_quiet(uint32_t most_turns) {
    for (uint8_t number = 0; number < FIXTURE_DRIVERS; number++) {
        fake_drivers[number].flood = false;
        fake_drivers[number].spin = false;
    }
    for (uint32_t turn = 0; turn < most_turns; turn++) {
        if (drvloop_turn(&fx_loop) != DRVLOOP_OK) return false;
        if (loop_settled()) return true;
    }
    return false;
}

void fake_flood_and_spin(uint8_t number, uint16_t system) {
    fake_driver *driver = &fake_drivers[number];
    driver->flood = true;
    driver->flood_system = system;
    driver->spin = true;
    driver->spin_left = UINT32_MAX;
}

void fx_ring_to(uint8_t number) {
    fx_settings.bindings[fx_settings.binding_count] = (drv_binding){.system = LONE, .kind = LONE_RING, .driver = number};
    fx_settings.binding_count++;
}

