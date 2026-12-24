#include <string.h>

#include "systems/desk/work/site_rest/src/site_rest_internal.h"

static site_rest_decision site_rest_refuse(uint8_t reason, uint8_t stop_reason,
                                           uint32_t run_id, int64_t until_us) {
    site_rest_decision decision = {0};
    decision.until_us = until_us;
    decision.run_id = run_id;
    decision.reason = reason;
    decision.stop_reason = stop_reason;
    return decision;
}

static bool site_rest_other_active(const site_rest_state *state,
                                   const uint8_t site_key[WORK_HASH_BYTES]) {
    if (state->has_active_run == 0u) return false;
    return memcmp(state->active_site_key, site_key, WORK_HASH_BYTES) != 0;
}

static bool site_rest_check_blocked(const site_rest_state *state,
                                    const uint8_t site_key[WORK_HASH_BYTES],
                                    int64_t now_us, site_rest_decision *out_decision) {
    const site_rest_site *site = site_rest_find_site_const(state, site_key);
    const site_rest_item *item = site_rest_oldest_item_for_site(state, site_key);
    if (item != NULL) {
        int64_t until_us = site != NULL && site->has_rest != 0u ? site->rest_until_us : 0;
        *out_decision = site_rest_refuse(WORK_START_WAITS_PERSON, item->stop_reason, item->run_id, until_us);
        return true;
    }
    if (site != NULL && site->has_rest != 0u && now_us < site->rest_until_us) {
        *out_decision = site_rest_refuse(WORK_START_RESTING, site->rest_stop_reason,
                                         site->rest_run_id, site->rest_until_us);
        return true;
    }
    return false;
}

static bool site_rest_check_timing(const site_rest_state *state,
                                   const uint8_t site_key[WORK_HASH_BYTES],
                                   int64_t now_us, site_rest_decision *out_decision) {
    const site_rest_site *site = site_rest_find_site_const(state, site_key);
    uint32_t gap_s = site_rest_effective_gap_s(state);
    if (site != NULL && site->has_last_run_end != 0u && gap_s > 0u) {
        int64_t gap_until = site_rest_add_sec_sat(site->last_run_end_us, gap_s);
        if (now_us < gap_until) {
            *out_decision = site_rest_refuse(WORK_START_TOO_SOON, 0u, 0u, gap_until);
            return true;
        }
    }
    if (!site_rest_in_working_hours(state, now_us)) {
        *out_decision = site_rest_refuse(WORK_START_OUTSIDE_HOURS, 0u, 0u, 0);
        return true;
    }
    return false;
}

site_rest_decision site_rest_may_start(const site_rest_state *state,
                                       const uint8_t site_key[WORK_HASH_BYTES],
                                       int64_t now_us) {
    site_rest_decision decision = {.allowed = 1u, .reason = WORK_START_ALLOWED};
    if (state == NULL || site_key == NULL) return site_rest_refuse(WORK_START_OTHER_ACTIVE, 0u, 0u, 0);
    if (!site_rest_site_enabled(state, site_key)) {
        return site_rest_refuse(WORK_START_DISABLED, 0u, 0u, 0);
    }
    if (site_rest_check_blocked(state, site_key, now_us, &decision)) return decision;
    if (site_rest_other_active(state, site_key)) {
        return site_rest_refuse(WORK_START_OTHER_ACTIVE, 0u, state->active_run_id, 0);
    }
    if (site_rest_check_timing(state, site_key, now_us, &decision)) return decision;
    return decision;
}

static uint8_t site_rest_site_code(bool active, uint32_t open_count, bool resting) {
    if (open_count > 0u) return SITE_REST_WAITING_PERSON;
    if (resting) return SITE_REST_RESTING;
    if (active) return SITE_REST_ACTIVE;
    return SITE_REST_IDLE;
}

static void site_rest_fill_site_times(const site_rest_state *state, const site_rest_site *site,
                                      int64_t now_us, site_rest_site_info *info) {
    uint32_t gap_s = site_rest_effective_gap_s(state);
    info->resting = site->has_rest != 0u && now_us < site->rest_until_us ? 1u : 0u;
    info->rest_until_us = site->has_rest != 0u ? site->rest_until_us : 0;
    info->rest_length_s = site->has_rest != 0u ? site->rest_length_s : 0u;
    info->warnings_7d = site_rest_count_recent_warnings(site, now_us);
    info->enabled = site->enabled != 0u ? 1u : 0u;
    info->has_last_run_end = site->has_last_run_end;
    info->last_run_end_us = site->last_run_end_us;
    if (site->has_last_run_end != 0u && gap_s > 0u) {
        info->gap_until_us = site_rest_add_sec_sat(site->last_run_end_us, gap_s);
    }
}

bool site_rest_get_site(const site_rest_state *state, const uint8_t site_key[WORK_HASH_BYTES],
                        int64_t now_us, site_rest_site_info *info) {
    const site_rest_site *site;
    const site_rest_item *oldest;
    if (state == NULL || site_key == NULL || info == NULL) return false;
    site = site_rest_find_site_const(state, site_key);
    if (site == NULL) return false;
    memset(info, 0, sizeof *info);
    memcpy(info->site_key, site->site_key, WORK_HASH_BYTES);
    oldest = site_rest_oldest_item_for_site(state, site_key);
    info->open_item_count = site_rest_site_open_count(state, site_key);
    site_rest_fill_site_times(state, site, now_us, info);
    info->active = state->has_active_run != 0u &&
        memcmp(state->active_site_key, site_key, WORK_HASH_BYTES) == 0 ? 1u : 0u;
    info->active_run_id = info->active != 0u ? state->active_run_id : 0u;
    info->wait_stop_reason = oldest != NULL ? oldest->stop_reason : 0u;
    info->wait_run_id = oldest != NULL ? oldest->run_id : 0u;
    info->state_code = site_rest_site_code(info->active != 0u, info->open_item_count, info->resting != 0u);
    return true;
}

static bool site_rest_item_before(const site_rest_item *left, const site_rest_item *right) {
    if (left->order_rank != right->order_rank) return left->order_rank < right->order_rank;
    return left->opened_time_us < right->opened_time_us;
}

static bool site_rest_item_after_prev(const site_rest_item *cand, uint32_t cand_index,
                                      const site_rest_item *prev, uint32_t prev_index) {
    if (prev == NULL) return true;
    if (site_rest_item_before(prev, cand)) return true;
    return cand->order_rank == prev->order_rank && cand->opened_time_us == prev->opened_time_us &&
           cand_index > prev_index;
}

static bool site_rest_pick_next_open(const site_rest_state *state, const site_rest_item *prev,
                                     uint32_t prev_index, uint32_t *out_index) {
    bool found = false;
    uint32_t best = 0;
    for (uint32_t index = 0; index < SITE_REST_MAX_ITEMS; index++) {
        const site_rest_item *cand = &state->items[index];
        if (cand->used == 0u || !site_rest_item_after_prev(cand, index, prev, prev_index)) {
            continue;
        }
        if (!found || site_rest_item_before(cand, &state->items[best])) {
            best = index;
            found = true;
        }
    }
    if (found) *out_index = best;
    return found;
}

static void site_rest_copy_item_info(const site_rest_item *src, site_rest_item_info *dest) {
    memset(dest, 0, sizeof *dest);
    memcpy(dest->site_key, src->site_key, WORK_HASH_BYTES);
    dest->opened_time_us = src->opened_time_us;
    dest->rest_until_us = src->rest_until_us;
    dest->order_rank = src->order_rank;
    dest->run_id = src->run_id;
    dest->stop_reason = src->stop_reason;
}

uint32_t site_rest_list_open(const site_rest_state *state, site_rest_item_info *items, uint32_t items_cap) {
    uint32_t written = 0;
    uint32_t prev_index = 0;
    const site_rest_item *prev = NULL;
    if (state == NULL || items == NULL || items_cap == 0u) return 0u;
    while (written < items_cap) {
        uint32_t next_index = 0;
        if (!site_rest_pick_next_open(state, prev, prev_index, &next_index)) break;
        site_rest_copy_item_info(&state->items[next_index], &items[written]);
        prev = &state->items[next_index];
        prev_index = next_index;
        written += 1u;
    }
    return written;
}

uint32_t site_rest_open_count(const site_rest_state *state) {
    uint32_t total = 0;
    if (state == NULL) return 0u;
    for (uint32_t index = 0; index < SITE_REST_MAX_ITEMS; index++) {
        if (state->items[index].used != 0u) total += 1u;
    }
    return total;
}

uint32_t site_rest_site_count(const site_rest_state *state) {
    uint32_t total = 0;
    if (state == NULL) return 0u;
    for (uint32_t index = 0; index < SITE_REST_MAX_SITES; index++) {
        if (state->sites[index].used != 0u) total += 1u;
    }
    return total;
}

uint32_t site_rest_warning_rest_s(const site_rest_state *state) {
    return state == NULL ? WORK_WARN_REST_DEFAULT_S : site_rest_effective_warn_s(state);
}

uint32_t site_rest_other_rest_s(const site_rest_state *state) {
    return state == NULL ? WORK_OTHER_REST_DEFAULT_S : site_rest_effective_other_s(state);
}

uint32_t site_rest_run_gap_s(const site_rest_state *state) {
    return state == NULL ? WORK_RUN_GAP_DEFAULT_S : site_rest_effective_gap_s(state);
}

bool site_rest_hours_enabled(const site_rest_state *state) {
    return state != NULL && state->hours_enabled != 0u;
}

uint16_t site_rest_work_start_min(const site_rest_state *state) {
    return state == NULL ? 0u : state->work_start_min;
}

uint16_t site_rest_work_end_min(const site_rest_state *state) {
    return state == NULL ? 0u : state->work_end_min;
}

bool site_rest_site_enabled(const site_rest_state *state, const uint8_t site_key[WORK_HASH_BYTES]) {
    const site_rest_site *site;
    if (state == NULL || site_key == NULL) return false;
    site = site_rest_find_site_const(state, site_key);
    if (site == NULL) return true;
    return site->enabled != 0u;
}

bool site_rest_site_looking(const site_rest_state *state, const uint8_t site_key[WORK_HASH_BYTES],
                            const uint8_t site_hash[WORK_HASH_BYTES]) {
    const site_rest_site *site;
    if (state == NULL || site_key == NULL || site_hash == NULL) return false;
    site = site_rest_find_site_const(state, site_key);
    return site != NULL && site->looking != 0u && memcmp(site->looking_hash, site_hash, WORK_HASH_BYTES) == 0;
}
