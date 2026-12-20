#include <string.h>

#include "systems/desk/work/site_rest/src/site_rest_internal.h"

void site_rest_site_key(uint16_t site_id, uint8_t out[WORK_HASH_BYTES]) {
    uint32_t low_byte = (uint32_t)site_id & 0xFFu;
    uint32_t high_byte = ((uint32_t)site_id >> 8u) & 0xFFu;
    if (out == NULL) return;
    memset(out, 0, WORK_HASH_BYTES);
    memcpy(&out[0], &low_byte, 1u);
    memcpy(&out[1], &high_byte, 1u);
}

int64_t site_rest_add_sec_sat(int64_t base_us, uint32_t secs) {
    int64_t delta = (int64_t)secs * (int64_t)SITE_REST_USEC_PER_SEC;
    if (base_us > INT64_MAX - delta) return INT64_MAX;
    return base_us + delta;
}

uint64_t site_rest_next_order(uint64_t *counter) {
    uint64_t current = *counter;
    if (current < UINT64_MAX) *counter = current + 1u;
    return current;
}

int64_t site_rest_utc_minute(int64_t now_us) {
    int64_t secs = now_us / (int64_t)SITE_REST_USEC_PER_SEC;
    int64_t rem_us = now_us % (int64_t)SITE_REST_USEC_PER_SEC;
    int64_t mins;
    int64_t day_min;
    if (rem_us < 0) secs -= 1;
    mins = secs / (int64_t)SITE_REST_SEC_PER_MIN;
    if (secs % (int64_t)SITE_REST_SEC_PER_MIN < 0) mins -= 1;
    day_min = mins % (int64_t)SITE_REST_MIN_PER_DAY;
    if (day_min < 0) day_min += (int64_t)SITE_REST_MIN_PER_DAY;
    return day_min;
}

bool site_rest_in_working_hours(const site_rest_state *state, int64_t now_us) {
    int64_t minute;
    if (state->hours_enabled == 0u) return true;
    if (state->work_start_min > WORK_UTC_MIN_MAX || state->work_end_min > WORK_UTC_MIN_MAX) {
        return false;
    }
    if (state->work_start_min == state->work_end_min) return true;
    minute = site_rest_utc_minute(now_us);
    if (state->work_start_min < state->work_end_min) {
        return minute >= (int64_t)state->work_start_min && minute < (int64_t)state->work_end_min;
    }
    return minute >= (int64_t)state->work_start_min || minute < (int64_t)state->work_end_min;
}

bool site_rest_is_warning_stop(uint8_t stop_reason) {
    return stop_reason == WORK_STOP_UNEXPECTED_SCREEN;
}

bool site_rest_is_person_stop(uint8_t result, uint8_t next_action) {
    return result == WORK_RESULT_STOPPED || result == WORK_RESULT_WAITS_PERSON ||
           next_action == WORK_NEXT_PERSON;
}

uint32_t site_rest_effective_warn_s(const site_rest_state *state) {
    if (state->warning_rest_s < WORK_WARN_REST_MIN_S ||
        state->warning_rest_s > WORK_WARN_REST_MAX_S) {
        return WORK_WARN_REST_DEFAULT_S;
    }
    return state->warning_rest_s;
}

uint32_t site_rest_effective_other_s(const site_rest_state *state) {
    if (state->other_rest_s > WORK_OTHER_REST_MAX_S) return WORK_OTHER_REST_DEFAULT_S;
    return state->other_rest_s;
}

uint32_t site_rest_effective_gap_s(const site_rest_state *state) {
    if (state->has_run_gap == 0u || state->run_gap_s > WORK_RUN_GAP_MAX_S) {
        return WORK_RUN_GAP_DEFAULT_S;
    }
    return state->run_gap_s;
}

site_rest_site *site_rest_find_site(site_rest_state *state, const uint8_t site_key[WORK_HASH_BYTES]) {
    for (uint32_t index = 0; index < SITE_REST_MAX_SITES; index++) {
        if (state->sites[index].used != 0u &&
            memcmp(state->sites[index].site_key, site_key, WORK_HASH_BYTES) == 0) {
            return &state->sites[index];
        }
    }
    return NULL;
}

const site_rest_site *site_rest_find_site_const(const site_rest_state *state,
                                                const uint8_t site_key[WORK_HASH_BYTES]) {
    for (uint32_t index = 0; index < SITE_REST_MAX_SITES; index++) {
        if (state->sites[index].used != 0u &&
            memcmp(state->sites[index].site_key, site_key, WORK_HASH_BYTES) == 0) {
            return &state->sites[index];
        }
    }
    return NULL;
}

static bool site_rest_is_evictable(const site_rest_state *state, const site_rest_site *site,
                                   int64_t now_us) {
    if (state->has_active_run != 0u &&
        memcmp(state->active_site_key, site->site_key, WORK_HASH_BYTES) == 0) {
        return false;
    }
    if (site_rest_site_open_count(state, site->site_key) > 0u) return false;
    if (site->has_rest != 0u && now_us < site->rest_until_us) return false;
    return true;
}

static site_rest_site *site_rest_evict_oldest(site_rest_state *state, int64_t now_us) {
    site_rest_site *victim = NULL;
    for (uint32_t index = 0; index < SITE_REST_MAX_SITES; index++) {
        site_rest_site *candidate = &state->sites[index];
        if (candidate->used == 0u || !site_rest_is_evictable(state, candidate, now_us)) {
            continue;
        }
        if (victim == NULL || candidate->order_rank < victim->order_rank) {
            victim = candidate;
        }
    }
    return victim;
}

site_rest_site *site_rest_alloc_site(site_rest_state *state, const uint8_t site_key[WORK_HASH_BYTES],
                                     int64_t now_us) {
    site_rest_site *found = site_rest_find_site(state, site_key);
    site_rest_site *slot = NULL;
    if (found != NULL) return found;
    for (uint32_t index = 0; index < SITE_REST_MAX_SITES; index++) {
        if (state->sites[index].used == 0u) {
            slot = &state->sites[index];
            break;
        }
    }
    if (slot == NULL) slot = site_rest_evict_oldest(state, now_us);
    if (slot == NULL) return NULL;
    memset(slot, 0, sizeof *slot);
    memcpy(slot->site_key, site_key, WORK_HASH_BYTES);
    slot->order_rank = site_rest_next_order(&state->next_site_order);
    slot->used = 1u;
    return slot;
}

void site_rest_record_run(site_rest_state *state, uint32_t run_id,
                          const uint8_t site_key[WORK_HASH_BYTES]) {
    uint32_t slot_index = state->run_ring_cursor % SITE_REST_MAX_RUNS;
    site_rest_run_ref *entry = &state->runs[slot_index];
    memset(entry, 0, sizeof *entry);
    memcpy(entry->site_key, site_key, WORK_HASH_BYTES);
    entry->run_id = run_id;
    entry->used = 1u;
    state->run_ring_cursor = (slot_index + 1u) % SITE_REST_MAX_RUNS;
}

const uint8_t *site_rest_find_run_site(const site_rest_state *state, uint32_t run_id) {
    uint32_t start = state->run_ring_cursor % SITE_REST_MAX_RUNS;
    if (state->has_active_run != 0u && state->active_run_id == run_id) {
        return state->active_site_key;
    }
    for (uint32_t step = 0; step < SITE_REST_MAX_RUNS; step++) {
        uint32_t slot_index = (start + SITE_REST_MAX_RUNS - 1u - step) % SITE_REST_MAX_RUNS;
        const site_rest_run_ref *entry = &state->runs[slot_index];
        if (entry->used != 0u && entry->run_id == run_id) return entry->site_key;
    }
    return NULL;
}

const site_rest_item *site_rest_find_open_item(const site_rest_state *state,
                                               const uint8_t site_key[WORK_HASH_BYTES],
                                               uint8_t stop_reason) {
    for (uint32_t index = 0; index < SITE_REST_MAX_ITEMS; index++) {
        const site_rest_item *item = &state->items[index];
        if (item->used != 0u && item->stop_reason == stop_reason &&
            memcmp(item->site_key, site_key, WORK_HASH_BYTES) == 0) {
            return item;
        }
    }
    return NULL;
}

const site_rest_item *site_rest_oldest_item_for_site(const site_rest_state *state,
                                                     const uint8_t site_key[WORK_HASH_BYTES]) {
    const site_rest_item *oldest = NULL;
    for (uint32_t index = 0; index < SITE_REST_MAX_ITEMS; index++) {
        const site_rest_item *item = &state->items[index];
        if (item->used == 0u || memcmp(item->site_key, site_key, WORK_HASH_BYTES) != 0) {
            continue;
        }
        if (oldest == NULL || item->order_rank < oldest->order_rank) oldest = item;
    }
    return oldest;
}

uint32_t site_rest_site_open_count(const site_rest_state *state,
                                   const uint8_t site_key[WORK_HASH_BYTES]) {
    uint32_t total = 0;
    for (uint32_t index = 0; index < SITE_REST_MAX_ITEMS; index++) {
        const site_rest_item *item = &state->items[index];
        if (item->used != 0u && memcmp(item->site_key, site_key, WORK_HASH_BYTES) == 0) {
            total += 1u;
        }
    }
    return total;
}

bool site_rest_has_matching_open(const site_rest_state *state,
                                 const uint8_t site_key[WORK_HASH_BYTES],
                                 uint8_t stop_reason) {
    if (stop_reason == WORK_STOP_NONE) {
        return site_rest_site_open_count(state, site_key) > 0u;
    }
    return site_rest_find_open_item(state, site_key, stop_reason) != NULL;
}

void site_rest_extend_rest(site_rest_site *site, int64_t until_us, uint8_t stop_reason, uint32_t run_id) {
    if (site->has_rest == 0u || until_us > site->rest_until_us) {
        site->rest_until_us = until_us;
        site->rest_stop_reason = stop_reason;
        site->rest_run_id = run_id;
        site->has_rest = 1u;
    }
}
