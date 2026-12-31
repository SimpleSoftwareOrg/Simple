#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/drv/clock/tests/kit.h"

enum { FLOOD_TURNS = 400, FAR_S = 3600 };

static drv_inlet flood_inlet;
static _Alignas(8) unsigned char flood_bytes[sizeof(kit_ask)];
static uint32_t flood_held_turns;
static bool flood_on_take;
static bool flooding;
static uint32_t tick_held_turns;
static uint32_t tick_held_after;

static void flood_band(void) {
    kit_ask ask = {.after_s = FAR_S, .act = flood_on_take ? ACT_WAKE : ACT_QUIET, .from_s = 0, .reserved = 0};
    evhost_input input = {.system = BAND, .kind = BEAT_ASK, .len = (uint32_t)sizeof ask, .payload = &ask};
    if (!flooding || drv_inlet_retry(&flood_inlet) != DRV_PUSHED) return;
    while (drv_inlet_push(&flood_inlet, &input) == DRV_PUSHED) continue;
}

static bool flood_take(void *self, const evhost_delivery *delivery) {
    (void)self;
    (void)delivery;
    if (flood_on_take) flood_band();
    return true;
}

static uint32_t flood_idle_ms(const void *self) {
    (void)self;
    return 0;
}

static void flood_turn(void *self, const drv_turn *turn) {
    (void)self;
    (void)turn;
    tick_held_turns += drvclock_holding(&clock_kit_clock, DRUM) ? 1u : 0u;
    flood_band();
    flood_held_turns += flood_inlet.holding ? 1u : 0u;
}

static bool flood_busy(const void *self) {
    (void)self;
    return false;
}

static const drv_ops flood_ops = {.take = flood_take, .idle_ms = flood_idle_ms,
                                  .turn = flood_turn, .busy = flood_busy};

static bool flood_open(bool on_take) {
    clock_kit_reset();
    flood_inlet = (drv_inlet){.host = &clock_kit_host, .bytes = flood_bytes, .capacity = (uint32_t)sizeof flood_bytes};
    flood_held_turns = 0;
    flood_on_take = on_take;
    flooding = true;
    tick_held_turns = 0;
    tick_held_after = 0;
    kit_drum_every_s = 1;
    clock_kit_set.beside = (drv){.self = NULL, .ops = &flood_ops, .inlet = &flood_inlet};
    if (!clock_kit_open()) return false;
    return clock_kit_turn() == DRVLOOP_OK && kit_first_ticks_seen();
}

static bool flooded_turns(uint32_t count, uint64_t step_ms) {
    for (uint32_t index = 0; index < count; index++) {
        kit_advance(step_ms);
        if (clock_kit_turn() != DRVLOOP_OK) return false;
        tick_held_after += drvclock_holding(&clock_kit_clock, DRUM) ? 1u : 0u;
    }
    return true;
}

static bool every_drum_second_once(uint32_t last_s) {
    uint32_t count = kit_ticks_of(DRUM);
    if (count == 0 || kit_tallies[DRUM].seconds != last_s) return false;
    for (uint32_t index = 0; index < count; index++) {
        if (kit_tick_at(DRUM, index)->asked_s > kit_tick_at(DRUM, index)->at_s) return false;
    }
    return kit_tick_at(DRUM, count - 1u)->at_s == last_s;
}

static void t_the_clock_slot_ticks_a_flooded_inbox_every_second(ctest_t *test) {
    CHECK(test, flood_open(false));
    CHECK(test, flooded_turns(FLOOD_TURNS, 1000));
    CHECK(test, flood_held_turns >= FLOOD_TURNS);
    CHECK_EQ_U64(test, tick_held_turns + tick_held_after, 0);
    CHECK_EQ_U64(test, kit_ticks_of(DRUM), FLOOD_TURNS);
    for (uint32_t index = 0; index < FLOOD_TURNS; index++) CHECK_EQ_U64(test, kit_tick_at(DRUM, index)->missed, 0);
    CHECK(test, every_drum_second_once(FLOOD_TURNS));
    CHECK_EQ_U64(test, kit_ticks_of(BEAT) + kit_ticks_of(HORN), 0);
    CHECK(test, kit_tallies[BEAT].asks >= (uint64_t)FLOOD_TURNS * (KIT_INBOX_INPUTS - 1u));
}

static void t_a_tick_held_by_refills_goes_in_before_the_next_refill(ctest_t *test) {
    CHECK(test, flood_open(true));
    CHECK(test, flooded_turns(FLOOD_TURNS, 1000));
    CHECK(test, tick_held_turns > 0);
    CHECK_EQ_U64(test, tick_held_after, 0);
    CHECK(test, kit_tallies[BEAT].wakes > (uint64_t)FLOOD_TURNS * DRVLOOP_RUN_STEPS / 2u);
    flooding = false;
    CHECK_EQ_I64(test, clock_kit_turns(2, 0), DRVLOOP_OK);
    CHECK(test, !drvclock_holding(&clock_kit_clock, DRUM));
    CHECK(test, every_drum_second_once(kit_now_s()));
}

static void t_turns_under_a_second_apart_tick_each_whole_second_once(ctest_t *test) {
    CHECK(test, flood_open(false));
    CHECK(test, flooded_turns(FLOOD_TURNS, 700));
    CHECK_EQ_U64(test, tick_held_turns + tick_held_after, 0);
    CHECK_EQ_U64(test, kit_ticks_of(DRUM), kit_now_s());
    CHECK(test, every_drum_second_once(kit_now_s()));
}

CTEST_SUITE("drvclock_flood",
            {"the_clock_slot_ticks_a_flooded_inbox_every_second", t_the_clock_slot_ticks_a_flooded_inbox_every_second},
            {"a_tick_held_by_refills_goes_in_before_the_next_refill", t_a_tick_held_by_refills_goes_in_before_the_next_refill},
            {"turns_under_a_second_apart_tick_each_whole_second_once",
             t_turns_under_a_second_apart_tick_each_whole_second_once})
