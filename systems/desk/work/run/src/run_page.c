#include <string.h>

#include "systems/desk/work/run/src/run_glue.h"
#include "systems/desk/work/site_rest/site_rest.h"

bool run_is_page_run(const run_state *state, uint32_t run_id) {
    return state->page_run_id != 0u && state->page_run_id == run_id;
}

void run_state_on_page_plan(run_state *state, const ev_head *head, const work_page_plan_loaded *event, ev_bytes tail) {
    (void)head;
    if (!run_page_plan_ok(event, tail)) return;
    memcpy(state->page_plan_hash, event->plan_hash, sizeof state->page_plan_hash);
    state->has_page_plan = 1u;
}

void run_state_on_page_started(run_state *state, const ev_head *head, const work_page_run_started *event) {
    (void)head;
    state->page_run_id = event->run_id;
    state->page_site_id = event->site_id;
    state->page_active = 1u;
    state->last_run_id = event->run_id;
}

void run_state_on_page_releases(run_state *state, const ev_head *head, const work_page_release_wanted *event) {
    (void)head;
    if (event->state == WORK_PAGE_STATE_RELEASES && run_is_page_run(state, event->run_id)) state->page_active = 1u;
}

void run_state_on_page_moved(run_state *state, const ev_head *head, const work_page_moved *event) {
    (void)head;
    if (event->state == WORK_PAGE_STATE_IDLE && run_is_page_run(state, event->run_id)) state->page_active = 0u;
}

void run_page_ended(run_state *state, const work_run_ended *event) {
    if (state->page_active == 0u) return;
    state->page_active = 0u;
    state->page_waits = event->result != WORK_RESULT_DONE || event->next_action == WORK_NEXT_PERSON ? 1u : 0u;
    state->page_wait_reason = event->stop_reason;
}

void run_state_on_site_cleared(run_state *state, const ev_head *head, const work_site_cleared *event) {
    uint8_t site_key[WORK_HASH_BYTES];
    (void)head;
    if (state->page_waits == 0u || event->person_id == 0u || event->stop_reason > WORK_STOP_MAX) return;
    if (event->stop_reason != WORK_STOP_NONE && event->stop_reason != state->page_wait_reason) return;
    site_rest_site_key(state->page_site_id, site_key);
    if (memcmp(site_key, event->site_key, sizeof site_key) == 0) state->page_waits = 0u;
}
