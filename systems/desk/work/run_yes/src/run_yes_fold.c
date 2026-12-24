#include <string.h>

#include "systems/desk/work/run_yes/src/run_yes_internal.h"

enum { RUN_YES_USEC = 1000000 };

static bool run_yes_nothing(const uint8_t *hash) {
    for (uint32_t index = 0u; index < WORK_HASH_BYTES; index++) {
        if (hash[index] != 0u) return false;
    }
    return true;
}

static bool run_yes_time_ok(const work_run_yes_set *event) {
    int64_t most = (int64_t)WORK_YES_HOST_MOST_S * RUN_YES_USEC;
    return event->given_time_us > 0 && event->end_time_us > event->given_time_us && event->end_time_us - event->given_time_us <= most;
}

static bool run_yes_whole(const work_run_yes_set *event) {
    return event->sender == WORK_SENT_BY_HOST && event->person_id != 0u && run_yes_time_ok(event) && !run_yes_nothing(event->plan_hash) &&
           !run_yes_nothing(event->site_hash) && !run_yes_nothing(event->text_hash) && !run_yes_nothing(event->site_key);
}

static void run_yes_take_back(run_yes_state *state) {
    if (state->given != 0u) state->taken_back = 1u;
    state->given = 0u;
}

void run_yes_state_on_set(run_yes_state *state, const ev_head *head, const work_run_yes_set *event) {
    bool in_use = state->used != 0u && state->run_open != 0u;
    if (event->given != 0u && in_use) return;
    if (event->given == 0u || !run_yes_whole(event) || event->given_time_us > head->time_us) {
        run_yes_take_back(state);
        return;
    }
    state->given = 1u;
    state->taken_back = 0u;
    state->used = 0u;
    state->used_run_id = 0u;
    state->person_id = event->person_id;
    state->given_time_us = event->given_time_us;
    state->end_time_us = event->end_time_us;
    memcpy(state->yes_plan_hash, event->plan_hash, sizeof state->yes_plan_hash);
    memcpy(state->yes_site_hash, event->site_hash, sizeof state->yes_site_hash);
    memcpy(state->yes_text_hash, event->text_hash, sizeof state->yes_text_hash);
    memcpy(state->yes_site_key, event->site_key, sizeof state->yes_site_key);
}

void run_yes_state_on_plan(run_yes_state *state, const ev_head *head, const work_page_plan_loaded *event) {
    (void)head;
    state->has_plan = 1u;
    state->own_test = event->own_test;
    memcpy(state->plan_hash, event->plan_hash, sizeof state->plan_hash);
    memcpy(state->site_hash, event->site_hash, sizeof state->site_hash);
}

void run_yes_state_on_run_started(run_yes_state *state, const ev_head *head, const work_page_run_started *event) {
    (void)head;
    state->run_open = 1u;
    state->run_id = event->run_id;
    if (state->given == 0u || state->used != 0u) return;
    if (memcmp(state->yes_plan_hash, event->plan_hash, WORK_HASH_BYTES) != 0) return;
    state->used = 1u;
    state->used_run_id = event->run_id;
}

void run_yes_state_on_run_ended(run_yes_state *state, const ev_head *head, const work_run_ended *event) {
    (void)head;
    if (event->run_id == state->run_id) state->run_open = 0u;
}

void run_yes_state_on_answered(run_yes_state *state, const ev_head *head, const work_yes_answered *event) {
    (void)head;
    if (event->request_num > state->last_num) state->last_num = event->request_num;
}
