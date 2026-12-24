#include <string.h>

#include "systems/desk/guest/console_lock/src/console_lock_glue.h"

uint32_t console_lock_site_count(const console_lock_state *state) {
    return state->site_count > CONSOLE_SITES_MAX ? CONSOLE_SITES_MAX : state->site_count;
}

uint32_t console_lock_probe_limit(const console_lock_state *state) {
    if (state->settings_set == 0u) return GUEST_CONSOLE_PROBE_LIMIT_DEFAULT;
    if (state->probe_limit_ticks < GUEST_CONSOLE_PROBE_LIMIT_MIN) return GUEST_CONSOLE_PROBE_LIMIT_MIN;
    if (state->probe_limit_ticks > GUEST_CONSOLE_PROBE_LIMIT_MAX) return GUEST_CONSOLE_PROBE_LIMIT_MAX;
    return state->probe_limit_ticks;
}

uint32_t console_lock_rest_ticks(const console_lock_state *state) {
    if (state->settings_set == 0u) return GUEST_CONSOLE_REST_DEFAULT;
    if (state->rest_ticks > GUEST_CONSOLE_REST_MAX) return GUEST_CONSOLE_REST_MAX;
    return state->rest_ticks;
}

uint32_t console_lock_rest_after_tick(const console_lock_state *state, uint64_t advance) {
    uint64_t step = state->rest_fresh != 0u ? 1u : advance;
    return console_lock_sat_sub_u32(state->rest_remaining, step);
}

uint8_t console_lock_norm_probe(uint8_t raw_status) {
    if (raw_status == GUEST_CONSOLE_PROBE_HELD) return GUEST_CONSOLE_PROBE_HELD;
    if (raw_status == GUEST_CONSOLE_PROBE_FREE) return GUEST_CONSOLE_PROBE_FREE;
    return GUEST_CONSOLE_PROBE_UNKNOWN;
}

uint64_t console_lock_next_check_id(const console_lock_state *state) {
    return state->next_check_id == 0u ? 1u : state->next_check_id;
}

uint32_t console_lock_sat_add_u32(uint32_t left, uint64_t right) {
    uint64_t sum;
    uint32_t result = 0u;
    if (right > UINT64_MAX - (uint64_t)left) return UINT32_MAX;
    sum = (uint64_t)left + right;
    if (sum > UINT32_MAX) return UINT32_MAX;
    memcpy(&result, &sum, sizeof result);
    return result;
}

uint32_t console_lock_sat_sub_u32(uint32_t left, uint64_t right) {
    uint64_t diff;
    uint32_t result = 0u;
    if (right >= (uint64_t)left) return 0u;
    diff = (uint64_t)left - right;
    memcpy(&result, &diff, sizeof result);
    return result;
}

uint64_t console_lock_sat_add_u64(uint64_t left, uint64_t right) {
    if (right > UINT64_MAX - left) return UINT64_MAX;
    return left + right;
}

uint32_t console_lock_find_site(const console_lock_state *state, uint16_t site_id) {
    uint32_t count = console_lock_site_count(state);
    for (uint32_t index = 0; index < count; index++) {
        if (state->sites[index].site_id == site_id) return index;
    }
    return CONSOLE_SITES_MAX;
}

uint32_t console_lock_next_pending(const console_lock_state *state, uint16_t skip_site_id, bool skip_any) {
    uint32_t count = console_lock_site_count(state);
    for (uint32_t index = 0; index < count; index++) {
        if (skip_any && state->sites[index].site_id == skip_site_id) continue;
        if (state->sites[index].check_state == CONSOLE_SITE_PENDING) return index;
    }
    return CONSOLE_SITES_MAX;
}

void console_lock_reset_sites(console_lock_state *state) {
    uint32_t count = console_lock_site_count(state);
    for (uint32_t index = 0; index < count; index++) {
        state->sites[index].check_state = CONSOLE_SITE_PENDING;
    }
}

bool console_lock_takes_back(const guest_console_landmark_set *event) {
    for (uint32_t index = 0u; index < EV_BLOB_HASH_BYTES; index++) {
        if (event->playbook_hash[index] != 0u) return false;
    }
    return true;
}

void console_lock_forget_site(console_lock_state *state, uint16_t site_id) {
    uint32_t last = console_lock_site_count(state);
    uint32_t index = console_lock_find_site(state, site_id);
    if (index >= last) return;
    last--;
    for (; index < last; index++) state->sites[index] = state->sites[index + 1u];
    memset(&state->sites[last], 0, sizeof state->sites[last]);
    state->site_count = last;
    if (state->active_site_id == site_id) state->awaiting_check = 0u;
    console_lock_reset_sites(state);
}

bool console_lock_settings_valid(const guest_console_settings_set *event) {
    if (event->probe_limit_ticks < GUEST_CONSOLE_PROBE_LIMIT_MIN) return false;
    if (event->probe_limit_ticks > GUEST_CONSOLE_PROBE_LIMIT_MAX) return false;
    return event->rest_ticks <= GUEST_CONSOLE_REST_MAX;
}

bool console_lock_probe_free_fresh(const console_lock_state *state) {
    return state->last_probe == GUEST_CONSOLE_PROBE_FREE && state->probe_timed_out == 0u;
}

bool console_lock_check_matches(const console_lock_state *state, const guest_console_landmark_checked *event) {
    if (!console_lock_probe_free_fresh(state) || state->rest_remaining != 0u) return false;
    if (state->awaiting_check == 0u || state->stop_emitted != 0u) return false;
    return event->check_id == state->active_check_id && event->site_id == state->active_site_id;
}

static uint8_t console_lock_free_reason(const console_lock_state *state) {
    if (state->stop_emitted != 0u) return CONSOLE_LOCK_REASON_SIGNIN;
    if (state->rest_remaining > 0u) return CONSOLE_LOCK_REASON_REST;
    if (console_lock_site_count(state) == 0u) return CONSOLE_LOCK_REASON_NO_LANDMARK;
    return CONSOLE_LOCK_REASON_LANDMARK_PENDING;
}

uint8_t console_lock_reason(const console_lock_state *state) {
    if (state == NULL) return CONSOLE_LOCK_REASON_START;
    if (state->work_allowed != 0u && console_lock_probe_free_fresh(state)) return CONSOLE_LOCK_REASON_NONE;
    if (state->probe_timed_out != 0u) return CONSOLE_LOCK_REASON_PROBE_TIMEOUT;
    if (state->last_probe == 0u) return CONSOLE_LOCK_REASON_START;
    if (state->last_probe == GUEST_CONSOLE_PROBE_HELD) return CONSOLE_LOCK_REASON_HELD;
    if (state->last_probe != GUEST_CONSOLE_PROBE_FREE) return CONSOLE_LOCK_REASON_UNKNOWN;
    return console_lock_free_reason(state);
}

bool console_lock_work_allowed(const console_lock_state *state) {
    return console_lock_reason(state) == CONSOLE_LOCK_REASON_NONE;
}

uint64_t console_lock_connect_count(const console_lock_state *state) {
    return state == NULL ? 0u : state->connect_count;
}

uint64_t console_lock_held_ticks(const console_lock_state *state) {
    return state == NULL ? 0u : state->held_ticks;
}

int64_t console_lock_last_change_time(const console_lock_state *state) {
    return state == NULL ? 0 : state->last_change_time_us;
}

uint8_t console_lock_last_landmark(const console_lock_state *state) {
    return state == NULL ? CONSOLE_LANDMARK_NONE : state->last_landmark;
}

void console_lock_get_status(const console_lock_state *state, console_lock_status *out_status) {
    uint8_t reason;
    if (out_status == NULL) return;
    memset(out_status, 0, sizeof *out_status);
    reason = console_lock_reason(state);
    out_status->lock_reason = reason;
    out_status->work_allowed = reason == CONSOLE_LOCK_REASON_NONE ? 1u : 0u;
    if (state == NULL) return;
    out_status->connect_count = state->connect_count;
    out_status->held_ticks = state->held_ticks;
    out_status->last_change_time_us = state->last_change_time_us;
    out_status->last_landmark = state->last_landmark;
}
