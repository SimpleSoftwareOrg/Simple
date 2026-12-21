#include <string.h>

#include "systems/desk/work/site_rest/src/site_rest_internal.h"

static void site_rest_emit_allowed(const work_run_wanted *event, ev_out *out) {
    work_site_start_allowed allowed;
    memset(&allowed, 0, sizeof allowed);
    memcpy(allowed.job_id, event->job_id, WORK_SEAMS_JOB_ID_BYTES);
    memcpy(allowed.pub_id, event->pub_id, WORK_SEAMS_PUB_ID_BYTES);
    memcpy(allowed.playbook_hash, event->playbook_hash, WORK_HASH_BYTES);
    memcpy(allowed.content_hash, event->content_hash, WORK_HASH_BYTES);
    allowed.site_id = event->site_id;
    allowed.flags = event->flags;
    (void)site_rest_emit_start_allowed(out, &allowed);
}

void site_rest_on_run_wanted(const ev_view *view, const ev_head *head,
                             const work_run_wanted *event, ev_out *out) {
    const site_rest_state *state = site_rest_read_state(view);
    uint8_t site_key[WORK_HASH_BYTES];
    site_rest_decision decision;
    work_site_start_refused refused;
    if (state == NULL) return;
    site_rest_site_key(event->site_id, site_key);
    decision = site_rest_may_start(state, site_key, head->time_us);
    if (decision.allowed != 0u) {
        site_rest_emit_allowed(event, out);
        return;
    }
    memset(&refused, 0, sizeof refused);
    memcpy(refused.site_key, site_key, WORK_HASH_BYTES);
    refused.until_us = decision.until_us;
    refused.run_id = decision.run_id;
    refused.reason = decision.reason;
    refused.stop_reason = decision.stop_reason;
    (void)site_rest_emit_work_site_start_refused(out, &refused);
}

static void site_rest_maybe_emit_person(const site_rest_state *state,
                                        const uint8_t site_key[WORK_HASH_BYTES],
                                        const work_person_needed *candidate,
                                        ev_out *out) {
    const site_rest_site *site;
    work_person_needed emitted;
    uint32_t rest_s;
    if (candidate->stop_reason > WORK_STOP_MAX) return;
    if (site_rest_find_open_item(state, site_key, candidate->stop_reason) != NULL) return;
    site = site_rest_find_site_const(state, site_key);
    rest_s = site_rest_is_warning_stop(candidate->stop_reason) ?
        site_rest_next_warning_rest_s(state, site, candidate->rest_until_us)
        : site_rest_effective_other_s(state);
    emitted = *candidate;
    emitted.rest_until_us = rest_s > 0u ?
        site_rest_add_sec_sat(candidate->rest_until_us, rest_s) : 0;
    (void)site_rest_emit_work_person_needed(out, &emitted);
}

void site_rest_on_run_ended(const ev_view *view, const ev_head *head,
                            const work_run_ended *event, ev_out *out) {
    const site_rest_state *state = site_rest_read_state(view);
    const uint8_t *site_key;
    work_person_needed candidate;
    if (state == NULL) return;
    if (!site_rest_is_person_stop(event->result, event->next_action)) return;
    site_key = site_rest_find_run_site(state, event->run_id);
    if (site_key == NULL) return;
    memset(&candidate, 0, sizeof candidate);
    memcpy(candidate.site_key, site_key, WORK_HASH_BYTES);
    candidate.rest_until_us = head->time_us;
    candidate.run_id = event->run_id;
    candidate.stop_reason = event->stop_reason;
    site_rest_maybe_emit_person(state, site_key, &candidate, out);
}

void site_rest_on_readback_ended(const ev_view *view, const ev_head *head,
                                 const work_readback_ended *event, ev_out *out) {
    const site_rest_state *state = site_rest_read_state(view);
    const uint8_t *site_key;
    work_person_needed candidate;
    if (state == NULL || event->next_action != WORK_NEXT_PERSON) return;
    if (state->has_active_run != 0u && state->active_run_id == event->run_id) return;
    site_key = site_rest_find_run_site(state, event->run_id);
    if (site_key == NULL) return;
    memset(&candidate, 0, sizeof candidate);
    memcpy(candidate.site_key, site_key, WORK_HASH_BYTES);
    candidate.rest_until_us = head->time_us;
    candidate.run_id = event->run_id;
    candidate.stop_reason = event->stop_reason;
    site_rest_maybe_emit_person(state, site_key, &candidate, out);
}

static uint8_t site_rest_clear_problem(const site_rest_state *state,
                                       const work_site_cleared *event) {
    if (event->person_id == 0u) return WORK_CLEAR_REFUSE_BAD_PERSON;
    if (event->stop_reason > WORK_STOP_MAX) return WORK_CLEAR_REFUSE_BAD_REASON;
    if (site_rest_find_site_const(state, event->site_key) == NULL) {
        return WORK_CLEAR_REFUSE_UNKNOWN_SITE;
    }
    if (!site_rest_has_matching_open(state, event->site_key, event->stop_reason)) {
        return WORK_CLEAR_REFUSE_NOTHING_OPEN;
    }
    return 0u;
}

void site_rest_on_site_cleared(const ev_view *view, const ev_head *head,
                               const work_site_cleared *event, ev_out *out) {
    const site_rest_state *state = site_rest_read_state(view);
    work_site_clear_refused refused;
    uint8_t problem;
    (void)head;
    if (state == NULL) return;
    problem = site_rest_clear_problem(state, event);
    if (problem == 0u) return;
    memset(&refused, 0, sizeof refused);
    memcpy(refused.site_key, event->site_key, WORK_HASH_BYTES);
    refused.person_id = event->person_id;
    refused.reason = problem;
    refused.stop_reason = event->stop_reason > WORK_STOP_MAX ? 0u : event->stop_reason;
    (void)site_rest_emit_work_site_clear_refused(out, &refused);
}
