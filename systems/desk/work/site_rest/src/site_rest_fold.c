#include <string.h>

#include "systems/desk/work/site_rest/src/site_rest_internal.h"

static void site_rest_touch_last_end(site_rest_site *site, int64_t time_us) {
    if (site->has_last_run_end == 0u || time_us > site->last_run_end_us) {
        site->last_run_end_us = time_us;
        site->has_last_run_end = 1u;
    }
}

void site_rest_state_on_run_started(site_rest_state *state, const ev_head *head,
                                    const work_run_started *event) {
    uint8_t site_key[WORK_HASH_BYTES];
    site_rest_site *site;
    site_rest_site_key(event->site_id, site_key);
    site = site_rest_alloc_site(state, site_key, head->time_us);
    (void)site;
    site_rest_record_run(state, event->run_id, site_key);
    memcpy(state->active_site_key, site_key, WORK_HASH_BYTES);
    state->active_run_id = event->run_id;
    state->has_active_run = 1u;
}

static void site_rest_apply_stop_rest(const site_rest_state *state, site_rest_site *site,
                                      int64_t time_us, const work_person_needed *info) {
    uint32_t rest_s;
    if (info->stop_reason > WORK_STOP_MAX) return;
    rest_s = site_rest_is_warning_stop(info->stop_reason) ?
        site_rest_effective_warn_s(state) : site_rest_effective_other_s(state);
    if (rest_s > 0u) {
        site_rest_extend_rest(site, site_rest_add_sec_sat(time_us, rest_s),
                              info->stop_reason, info->run_id);
    }
}

void site_rest_state_on_run_ended(site_rest_state *state, const ev_head *head,
                                  const work_run_ended *event) {
    const uint8_t *site_key = site_rest_find_run_site(state, event->run_id);
    site_rest_site *site;
    work_person_needed info = {.run_id = event->run_id, .stop_reason = event->stop_reason};
    if (state->has_active_run != 0u && state->active_run_id == event->run_id) {
        state->has_active_run = 0u;
    }
    if (site_key == NULL) return;
    site = site_rest_alloc_site(state, site_key, head->time_us);
    if (site == NULL) return;
    site_rest_touch_last_end(site, head->time_us);
    if (site_rest_is_person_stop(event->result, event->next_action)) {
        site_rest_apply_stop_rest(state, site, head->time_us, &info);
    }
}

void site_rest_state_on_readback_ended(site_rest_state *state, const ev_head *head,
                                       const work_readback_ended *event) {
    const uint8_t *site_key = site_rest_find_run_site(state, event->run_id);
    site_rest_site *site;
    work_person_needed info = {.run_id = event->run_id, .stop_reason = event->stop_reason};
    if (site_key == NULL) return;
    site = site_rest_alloc_site(state, site_key, head->time_us);
    if (site == NULL) return;
    site_rest_touch_last_end(site, head->time_us);
    if (event->next_action == WORK_NEXT_PERSON) {
        site_rest_apply_stop_rest(state, site, head->time_us, &info);
    }
}

void site_rest_state_on_tick(site_rest_state *state, const ev_head *head,
                             const work_tick *event) {
    (void)event;
    state->last_tick_time_us = head->time_us;
    state->has_tick_time = 1u;
}

void site_rest_state_on_clock_tick(site_rest_state *state, const ev_head *head,
                                   const clock_tick *event) {
    (void)event;
    state->last_tick_time_us = head->time_us;
    state->has_tick_time = 1u;
}

void site_rest_state_on_rest_set(site_rest_state *state, const ev_head *head,
                                 const work_site_rest_set *event) {
    (void)head;
    if (event->warning_rest_s < WORK_WARN_REST_MIN_S ||
        event->warning_rest_s > WORK_WARN_REST_MAX_S) {
        return;
    }
    if (event->other_rest_s > WORK_OTHER_REST_MAX_S) return;
    if (event->run_gap_s > WORK_RUN_GAP_MAX_S) return;
    state->warning_rest_s = event->warning_rest_s;
    state->other_rest_s = event->other_rest_s;
    state->run_gap_s = event->run_gap_s;
    state->has_run_gap = 1u;
}

void site_rest_state_on_hours_set(site_rest_state *state, const ev_head *head,
                                  const work_site_hours_set *event) {
    (void)head;
    if (event->enabled > 1u) return;
    if (event->start_min_utc > WORK_UTC_MIN_MAX || event->end_min_utc > WORK_UTC_MIN_MAX) return;
    state->work_start_min = event->start_min_utc;
    state->work_end_min = event->end_min_utc;
    state->hours_enabled = event->enabled;
}

static site_rest_item *site_rest_alloc_item(site_rest_state *state) {
    for (uint32_t index = 0; index < SITE_REST_MAX_ITEMS; index++) {
        if (state->items[index].used == 0u) return &state->items[index];
    }
    return NULL;
}

static void site_rest_write_item(site_rest_state *state, site_rest_item *item,
                                 int64_t time_us, const work_person_needed *event) {
    memset(item, 0, sizeof *item);
    memcpy(item->site_key, event->site_key, WORK_HASH_BYTES);
    item->opened_time_us = time_us;
    item->rest_until_us = event->rest_until_us;
    item->order_rank = site_rest_next_order(&state->next_item_order);
    item->run_id = event->run_id;
    item->stop_reason = event->stop_reason;
    item->used = 1u;
}

void site_rest_state_on_person_needed(site_rest_state *state, const ev_head *head,
                                      const work_person_needed *event) {
    site_rest_site *site;
    site_rest_item *item;
    if (event->stop_reason > WORK_STOP_MAX) return;
    if (site_rest_find_open_item(state, event->site_key, event->stop_reason) != NULL) return;
    site = site_rest_alloc_site(state, event->site_key, head->time_us);
    if (site == NULL) return;
    item = site_rest_alloc_item(state);
    if (item == NULL) return;
    site_rest_write_item(state, item, head->time_us, event);
    if (event->rest_until_us > 0) {
        site_rest_extend_rest(site, event->rest_until_us, event->stop_reason, event->run_id);
    }
}

void site_rest_state_on_site_cleared(site_rest_state *state, const ev_head *head,
                                     const work_site_cleared *event) {
    (void)head;
    if (event->person_id == 0u || event->stop_reason > WORK_STOP_MAX) return;
    if (site_rest_find_site(state, event->site_key) == NULL) return;
    for (uint32_t index = 0; index < SITE_REST_MAX_ITEMS; index++) {
        site_rest_item *item = &state->items[index];
        bool same_site = item->used != 0u &&
            memcmp(item->site_key, event->site_key, WORK_HASH_BYTES) == 0;
        bool match_reason = event->stop_reason == WORK_STOP_NONE ||
            item->stop_reason == event->stop_reason;
        if (same_site && match_reason) memset(item, 0, sizeof *item);
    }
}
