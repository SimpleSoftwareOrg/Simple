#include "apps/factory/disk_watch/disk_watch_plan.h"

uint32_t disk_watch_hold_threshold(void) {
    return DISK_WATCH_PRESSURE_HIGH;
}

bool disk_watch_hold_is_high(uint32_t pressure) {
    return pressure >= disk_watch_hold_threshold();
}

uint32_t disk_watch_hold_pressure_for(const disk_watch_item_t *item) {
    return item->urgent ? disk_watch_hold_threshold() : 0u;
}

static uint32_t disk_watch_hold_read(const disk_watch_state_t *state) {
    return state->pressure_fn != NULL ? state->pressure_fn(state->ctx) : 0u;
}

static bool disk_watch_hold_step(disk_watch_state_t *state, uint64_t now_ms, uint64_t wait_end) {
    if (now_ms >= wait_end) {
        state->all_answered = false;
        return false;
    }
    uint64_t next_look = state->last_look_ms + DISK_WATCH_LOOK_MS;
    uint64_t wake = next_look < wait_end ? next_look : wait_end;
    state->ops->rest_ms(state->ctx, wake - now_ms);
    return true;
}

static bool disk_watch_hold_tick(disk_watch_state_t *state, disk_watch_look_fn look, uint64_t now_ms) {
    if (now_ms >= state->max_end_ms) {
        state->life_ended = true;
        state->all_answered = false;
        return false;
    }
    if (now_ms >= state->last_look_ms + DISK_WATCH_LOOK_MS) {
        look(state, now_ms);
    }
    return !state->io_failed && !state->byte_capped;
}

bool disk_watch_hold_wait(disk_watch_state_t *state, disk_watch_look_fn look) {
    uint64_t wait_end = state->min_end_ms < state->max_end_ms ? state->min_end_ms : state->max_end_ms;
    while (!state->io_failed && !state->byte_capped) {
        uint64_t now_ms = state->ops->now_ms(state->ctx);
        if (!disk_watch_hold_tick(state, look, now_ms)) {
            return false;
        }
        if (!disk_watch_hold_is_high(disk_watch_hold_read(state))) {
            return true;
        }
        if (!disk_watch_hold_step(state, now_ms, wait_end)) {
            return false;
        }
    }
    return false;
}

void disk_watch_hold_run_items(disk_watch_state_t *state, disk_watch_look_fn look, disk_watch_item_fn handle) {
    const disk_watch_args_t *args = state->args;
    for (uint32_t idx = 0u; idx < args->item_count && !state->io_failed && !state->byte_capped; idx++) {
        if (args->items[idx].urgent) {
            handle(state, &args->items[idx]);
        }
    }
    for (uint32_t idx = 0u; idx < args->item_count && !state->io_failed && !state->byte_capped; idx++) {
        if (args->items[idx].urgent) {
            continue;
        }
        if (!disk_watch_hold_wait(state, look)) {
            return;
        }
        handle(state, &args->items[idx]);
    }
}
