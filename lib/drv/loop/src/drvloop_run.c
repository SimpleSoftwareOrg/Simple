#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/narrow.h"
#include "lib/drv/loop/drvloop.h"
#include "lib/drv/loop/src/drvloop_internal.h"

static bool any_busy(const drvloop *loop) {
    for (uint8_t index = 0; index < loop->config.driver_count; index++) {
        const drv *driver = &loop->drivers[index];
        if (driver->busy(driver->self)) return true;
    }
    return false;
}

static uint32_t time_away(const drvloop *loop, uint8_t index, int64_t now) {
    uint64_t left = loop->turn_ended_ms[index];
    if (left == 0 || now <= 0 || (uint64_t)now <= left) return 0;
    return core_at_most_u32((uint64_t)now - left, UINT32_MAX);
}

typedef struct watch_collect {
    uint32_t reserved;
    uint32_t dense;
    bool overflow;
} watch_collect;

static uint32_t call_report(drvloop *loop, uint8_t index, watch_collect *collect) {
    const drv *driver = &loop->drivers[index];
    uint32_t room_count = driver->watch_max;
    uint32_t reported = 0;
    if (driver->report != NULL) {
        drv_watch *room = room_count == 0 ? NULL : &loop->watches[collect->reserved];
        reported = driver->report(driver->self, room, room_count);
        if (reported > room_count) {
            reported = room_count;
            collect->overflow = true;
            loop->watch_overflows++;
        }
    }
    return reported;
}

static uint32_t report_one(drvloop *loop, uint8_t index, watch_collect *collect) {
    const drv *driver = &loop->drivers[index];
    uint32_t reserved = collect->reserved;
    uint32_t dense = collect->dense;
    uint32_t kept = call_report(loop, index, collect);
    loop->watch_offset[index] = dense;
    loop->watch_count[index] = kept;
    for (uint32_t row = 0; row < kept; row++) loop->watches[dense + row] = loop->watches[reserved + row];
    collect->reserved += driver->watch_max;
    collect->dense += kept;
    return kept;
}

static uint32_t collect_watches(drvloop *loop, bool *overflow) {
    watch_collect collect = {0, 0, false};
    for (uint8_t index = 0; index < loop->config.driver_count; index++) {
        (void)report_one(loop, index, &collect);
    }
    *overflow = collect.overflow;
    return collect.dense;
}

static void clear_ready(drvloop *loop, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) loop->watches[index].ready = 0;
}

static uint32_t wait_for_watches(drvloop *loop) {
    bool overflow = false;
    uint32_t count = collect_watches(loop, &overflow);
    uint32_t timeout;
    if (count == 0) return overflow ? 0 : drvloop_wait_ms(loop);
    clear_ready(loop, count);
    timeout = overflow ? 0 : drvloop_wait_ms(loop);
    loop->config.wait.wait(loop->config.wait.context, loop->watches, count, timeout);
    return 0;
}

static uint32_t time_spent(int64_t began, int64_t ended, uint32_t wait_ms) {
    uint64_t spent;
    if (began < 0 || ended <= began) return 0;
    spent = (uint64_t)ended - (uint64_t)began;
    if (spent <= wait_ms) return 0;
    spent -= wait_ms;
    if (spent > UINT32_MAX) return UINT32_MAX;
    return spent & UINT32_MAX;
}

static bool slow_said_lately(const drvloop *loop, uint8_t index) {
    uint64_t said = loop->slow_said_ms[index];
    uint64_t now = loop->turn_ended_ms[index];
    return said != 0 && now >= said && now - said < DRVLOOP_SLOW_EVERY_MS;
}

static uint32_t outside_since(drvloop *loop, uint8_t index) {
    uint64_t since = loop->outside_ms - loop->outside_told_ms[index];
    loop->outside_told_ms[index] = loop->outside_ms;
    return since > UINT32_MAX ? UINT32_MAX : since & UINT32_MAX;
}

static void note_slow_turn(drvloop *loop, uint8_t index, uint32_t spent) {
    const drvloop_slow_port *slow = &loop->slow;
    if (spent <= DRVLOOP_SLOW_MS || slow->say == NULL || slow_said_lately(loop, index)) return;
    loop->slow_said_ms[index] = loop->turn_ended_ms[index];
    slow->say(slow->context, index, spent);
}

static void turn_one(drvloop *loop, uint8_t index, uint32_t wait_ms) {
    const drv *driver = &loop->drivers[index];
    int64_t began = drvloop_now(loop);
    drv_turn turn = {.wait_ms = wait_ms, .away_ms = time_away(loop, index, began)};
    int64_t ended;
    turn.starts = evhost_starts(loop->config.host);
    turn.accept = !any_busy(loop);
    turn.low_space = loop->low_space;
    turn.outside_ms = outside_since(loop, index);
    turn.watch_count = loop->watch_count[index];
    turn.watches = turn.watch_count == 0 ? NULL : &loop->watches[loop->watch_offset[index]];
    driver->turn(driver->self, &turn);
    ended = drvloop_now(loop);
    loop->turn_ended_ms[index] = ended > 0 ? (uint64_t)ended : 0;
    if (index + 1u == loop->config.outside) loop->outside_ms += time_spent(began, ended, wait_ms);
    note_slow_turn(loop, index, time_spent(began, ended, wait_ms));
    if (loop->times != NULL) reqtime_turn_part(loop->times, index);
}

static bool turn_drivers(drvloop *loop) {
    uint8_t count = loop->config.driver_count;
    for (uint8_t index = 0; index < count; index++) {
        uint32_t wait_ms = 0;
        if (!evhost_is_open(loop->config.host)) return false;
        if (index + 1u == count) wait_ms = wait_for_watches(loop);
        turn_one(loop, index, wait_ms);
    }
    return evhost_is_open(loop->config.host);
}

static evhost_rc run_bounded(drvloop *loop) {
    uint32_t steps = 0;
    bool searching;
    evhost_rc result;
    do {
        evhost_ran ran;
        result = evhost_run(loop->config.host, &ran);
        steps += ran.steps;
        searching = ran.steps == 0;
    } while (result == EVHOST_OK && !searching && steps < DRVLOOP_RUN_STEPS);
    loop->work_left = result == EVHOST_OK;
    return result;
}

static drvloop_rc finish_turn(drvloop *loop, evhost_rc result) {
    evhost_space space;
    loop->host_rc = result;
    if (result != EVHOST_OK && result != EVHOST_IDLE && result != EVHOST_LOW_SPACE) return drvloop_stop(loop, result);
    if (!evhost_space_read(loop->config.host, &space)) return drvloop_stop(loop, EVHOST_NOT_OPEN);
    loop->low_space = result == EVHOST_LOW_SPACE || space.free_bytes < space.push_mark;
    return loop->low_space ? DRVLOOP_LOW_SPACE : DRVLOOP_OK;
}

static drvloop_rc close_stopped(drvloop *loop) {
    evhost_close(loop->config.host);
    return drvloop_stop(loop, EVHOST_NOT_OPEN);
}

drvloop_rc drvloop_turn(drvloop *loop) {
    if (loop == NULL || loop->config.host == NULL) return DRVLOOP_ARG;
    if (loop->stopped) return drvloop_stopped_code(loop->host_rc);
    if (!evhost_is_open(loop->config.host)) return close_stopped(loop);
    if (!turn_drivers(loop)) return close_stopped(loop);
    return finish_turn(loop, run_bounded(loop));
}
