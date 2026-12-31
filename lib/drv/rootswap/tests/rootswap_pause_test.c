#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/root/tests/fixture.h"
#include "lib/drv/rootswap/tests/swap_kit.h"
#include "lib/mod/clock/catalog/clock_catalog.h"

enum { SOME_TURNS = 4, STEP_MS = 200, FIRST_HOLD = 1, SECOND_HOLD = 2, RELEASE_HOLD = 3, MAX_STEPS = 400 };
enum { FIRST_PAUSE_MS = 5000, SECOND_PAUSE_MS = 10000, TAIL_FAIL_AT = 1, YOUNG_STEP_MS = 250, TEN_MIN_MAX_STEPS = 4000 };

typedef struct pause_watch {
    uint32_t holds;
    uint32_t let_go_calls;
    uint32_t calls_at_pause_start;
    uint64_t pause_end_ms;
    uint64_t first_gap_ms;
    uint64_t second_gap_ms;
    bool draining;
    bool half_open;
    bool pushed_in_drain;
    bool arm_tail_read;
    bool saw_open;
    bool saw_outside_drain;
    bool saw_at_shut_start;
    bool saw_in_pause;
    bool saw_mid_pause_push;
} pause_watch;

static pause_watch watch;
static simfs_watch data_watch;
static drvloop *watched_loop;
static rootswap_port inner_port;

static void reset_watch(void) {
    memset(&watch, 0, sizeof watch);
    memset(&data_watch, 0, sizeof data_watch);
    watched_loop = NULL;
}

static bool push_tick(void) {
    const clock_tick tick = {.at_s = FX_WALL_SECONDS};
    const evhost_input input = {.system = FX_FRONT, .kind = FX_TICK, .len = sizeof tick, .payload = &tick};
    return evhost_push(&rootswap_one.running.memory->host, &input) == EVHOST_OK;
}

static bool is_calm_without_half(const void *self) {
    (void)self;
    return !watch.half_open;
}

static bool is_busy_before_release(const void *self) {
    (void)self;
    return watch.holds < RELEASE_HOLD;
}

static bool is_busy_to_push_once(const void *self) {
    (void)self;
    if (watched_loop == NULL || !watched_loop->shut || watch.pushed_in_drain) return false;
    watch.pushed_in_drain = push_tick();
    return true;
}

static void record_let_go(void *self, uint64_t now_ms) {
    const uint64_t now = rootswap_now(&rootswap_one);
    (void)self;
    (void)now_ms;
    watch.let_go_calls++;
    if (watched_loop == NULL || !watched_loop->shut) watch.saw_open = true;
    if (rootswap_one.step != ROOTSWAP_DRAINING) watch.saw_outside_drain = true;
    if (now == rootswap_one.shut_ms) watch.saw_at_shut_start = true;
    if (now < watch.pause_end_ms) watch.saw_in_pause = true;
    watch.half_open = false;
}

static void arm_tail_if_ready(void) {
    const uint64_t synced = rawfile_synced_end(&rootswap_one.running.memory->host.file);
    if (!watch.arm_tail_read || !watch.pushed_in_drain || synced <= rootswap_one.beside.reader.start) return;
    watch.arm_tail_read = false;
    data_watch = (simfs_watch){.fail_kind = SIMFS_WATCH_READ_AT, .fail_at = TAIL_FAIL_AT, .name_len = sizeof "events.raw" - 1u};
    simfs_watch_set(&fx_data_fs, &data_watch);
}

static bool watch_wants_back(void *context, const rootswap_sight *sight) {
    if (rootswap_one.step == ROOTSWAP_DRAINING) arm_tail_if_ready();
    return inner_port.wants_back(context, sight);
}

static void note_pause_gap(uint64_t now) {
    const uint64_t gap = rootswap_one.again_ms - now;
    watch.pause_end_ms = rootswap_one.again_ms;
    if (watch.holds == FIRST_HOLD) watch.first_gap_ms = gap;
    if (watch.holds == SECOND_HOLD) {
        watch.second_gap_ms = gap;
        watch.calls_at_pause_start = watch.let_go_calls;
        watch.half_open = true;
    }
}

static void track_hold_change(uint64_t now) {
    const bool draining = rootswap_one.step == ROOTSWAP_DRAINING;
    if (draining && !watch.draining) watch.holds++;
    if (!draining && watch.draining) note_pause_gap(now);
    watch.draining = draining;
    if (draining || watch.holds != SECOND_HOLD || watch.saw_mid_pause_push) return;
    if (now - rootswap_one.ordered_ms >= ROOTSWAP_REQUESTS_MS) watch.saw_mid_pause_push = push_tick();
}

static bool start_with_driver(bool busy_holds) {
    drv *driver;
    root_fx_reset();
    reset_watch();
    if (!swap_kit_starts() || swap_kit_turns(SOME_TURNS) != ROOT_GOING) return false;
    swap_kit.offered = true;
    watched_loop = &rootswap_one.running.memory->loop;
    driver = &watched_loop->drivers[0];
    driver->calm = is_calm_without_half;
    driver->let_go = record_let_go;
    driver->busy = busy_holds ? is_busy_before_release : is_busy_to_push_once;
    inner_port = rootswap_one.port;
    rootswap_one.port.wants_back = watch_wants_back;
    return true;
}

static bool pause_state_clean(uint64_t now) {
    if (watch.holds != SECOND_HOLD || watch.draining || now >= watch.pause_end_ms) return true;
    return !watched_loop->shut && watch.half_open && watch.let_go_calls == watch.calls_at_pause_start;
}

static bool let_go_flags_clean(void) {
    return !watch.saw_open && !watch.saw_outside_drain && !watch.saw_at_shut_start && !watch.saw_in_pause;
}

static bool step_until_switched(void) {
    for (uint32_t step = 0; step < MAX_STEPS && swap_kit.ends == 0; step++) {
        const uint64_t before = rootswap_now(&rootswap_one);
        uint64_t now;
        if (swap_kit_turns(1) != ROOT_GOING) return false;
        now = rootswap_now(&rootswap_one);
        track_hold_change(now);
        if (!pause_state_clean(now)) return false;
        if (swap_kit.ends == 0 && now == before) simclock_advance(&fx_clock, STEP_MS);
    }
    return swap_kit.ends == 1 && swap_kit.end == ROOTSWAP_SWITCHED && swap_kit_running() == 1;
}

static bool growing_pause_ok(void) {
    if (watch.first_gap_ms != FIRST_PAUSE_MS || watch.second_gap_ms != SECOND_PAUSE_MS) return false;
    return watch.saw_mid_pause_push && !watch.half_open && watch.let_go_calls > watch.calls_at_pause_start;
}

static void t_let_go_is_skipped_in_growing_pauses_and_runs_only_shut(ctest_t *test) {
    CHECK(test, start_with_driver(true) && step_until_switched());
    CHECK_EQ_U64(test, watch.holds, RELEASE_HOLD);
    CHECK(test, growing_pause_ok() && let_go_flags_clean());
}

static bool reach_disk_pause(void) {
    watch.half_open = true;
    watch.arm_tail_read = true;
    for (uint32_t step = 0; step < MAX_STEPS && !data_watch.hit; step++) {
        const uint64_t before = rootswap_now(&rootswap_one);
        if (swap_kit_turns(1) != ROOT_GOING) return false;
        if (!data_watch.hit && rootswap_now(&rootswap_one) == before) simclock_advance(&fx_clock, STEP_MS);
    }
    simfs_watch_set(&fx_data_fs, NULL);
    watch.pause_end_ms = rootswap_one.retry.next_ms;
    return data_watch.hit && watch.pushed_in_drain && watch.pause_end_ms > rootswap_now(&rootswap_one) && !watched_loop->shut;
}

static bool stay_open_through_disk_pause(void) {
    watch.calls_at_pause_start = watch.let_go_calls;
    watch.half_open = true;
    while (rootswap_now(&rootswap_one) < watch.pause_end_ms) {
        const uint64_t before = rootswap_now(&rootswap_one);
        if (!watch.saw_mid_pause_push && !push_tick()) return false;
        watch.saw_mid_pause_push = true;
        if (swap_kit_turns(1) != ROOT_GOING) return false;
        if (rootswap_now(&rootswap_one) >= watch.pause_end_ms) break;
        if (watched_loop->shut || !watch.half_open || watch.let_go_calls != watch.calls_at_pause_start) return false;
        if (rootswap_now(&rootswap_one) == before) simclock_advance(&fx_clock, STEP_MS);
    }
    return watch.saw_mid_pause_push;
}

static bool finish_after_disk_pause(void) {
    for (uint32_t step = 0; step < MAX_STEPS && swap_kit.ends == 0; step++) {
        const uint64_t before = rootswap_now(&rootswap_one);
        if (swap_kit_turns(1) != ROOT_GOING) return false;
        if (swap_kit.ends == 0 && rootswap_now(&rootswap_one) == before) simclock_advance(&fx_clock, STEP_MS);
    }
    return swap_kit.ends == 1 && swap_kit.end == ROOTSWAP_SWITCHED && !watch.half_open;
}

static void t_let_go_is_skipped_in_disk_pause_after_ten_seconds(ctest_t *test) {
    CHECK(test, start_with_driver(false) && reach_disk_pause());
    CHECK(test, stay_open_through_disk_pause());
    CHECK(test, finish_after_disk_pause());
    CHECK(test, watch.let_go_calls > watch.calls_at_pause_start && let_go_flags_clean());
}

static uint64_t young_let_go_calls;

static void record_young_let_go(void *self, uint64_t now_ms) {
    (void)self;
    (void)now_ms;
    young_let_go_calls++;
}

static bool always_half_open(const void *self) {
    (void)self;
    return false;
}

static bool run_fresh_halves_until_end(uint64_t ordered) {
    for (uint32_t step = 0; step < TEN_MIN_MAX_STEPS && swap_kit.ends == 0; step++) {
        if (swap_kit_turns(1) != ROOT_GOING) return false;
        if (swap_kit.ends == 0) simclock_advance(&fx_clock, YOUNG_STEP_MS);
    }
    return swap_kit.ends == 1 && swap_kit.end == ROOTSWAP_REFUSED && rootswap_now(&rootswap_one) - ordered >= ROOTSWAP_GIVE_UP_MS;
}

static void t_fresh_halves_still_end_at_ten_minutes(ctest_t *test) {
    drv *driver;
    uint64_t ordered;
    root_fx_reset();
    reset_watch();
    young_let_go_calls = 0;
    CHECK(test, swap_kit_starts() && swap_kit_turns(SOME_TURNS) == ROOT_GOING);
    swap_kit.offered = true;
    driver = &rootswap_one.running.memory->loop.drivers[0];
    driver->calm = always_half_open;
    driver->let_go = record_young_let_go;
    ordered = rootswap_now(&rootswap_one);
    CHECK(test, run_fresh_halves_until_end(ordered));
    CHECK(test, young_let_go_calls > 0 && swap_kit_running() == 0);
}

CTEST_SUITE("rootswap_pause",
            {"let_go_is_skipped_in_growing_pauses_and_runs_only_shut", t_let_go_is_skipped_in_growing_pauses_and_runs_only_shut},
            {"let_go_is_skipped_in_disk_pause_after_ten_seconds", t_let_go_is_skipped_in_disk_pause_after_ten_seconds},
            {"fresh_halves_still_end_at_ten_minutes", t_fresh_halves_still_end_at_ten_minutes})
