#include <string.h>

#include "lib/fmt/url/url.h"
#include "systems/desk/work/club_ask/src/club_ask_internal.h"

static bool club_ask_config_ok(const work_club_config_set *event, ev_bytes tail) {
    if (event->host_bytes == 0u || event->host_bytes > WORK_CLUB_HOST_MAX || event->path_bytes > WORK_CLUB_PATH_MAX ||
        event->secret_name_bytes > WORK_CLUB_SECRET_MAX) return false;
    if (tail.bytes == NULL || tail.len != (uint32_t)event->host_bytes + event->path_bytes + event->secret_name_bytes) return false;
    return http_host_valid((core_str_t){(const char *)tail.bytes, event->host_bytes});
}

void club_ask_state_on_config(club_ask_state *state, const work_club_config_set *event, ev_bytes tail) {
    state->configured = 0u;
    if (!club_ask_config_ok(event, tail)) return;
    state->config = *event;
    memcpy(state->host, tail.bytes, event->host_bytes);
    memcpy(state->path, tail.bytes + event->host_bytes, event->path_bytes);
    memcpy(state->secret_name, tail.bytes + event->host_bytes + event->path_bytes, event->secret_name_bytes);
    state->configured = 1u;
}

void club_ask_state_on_job(club_ask_state *state, const work_club_job_content *event) {
    if (event->committed == 0u) return;
    state->job = *event;
    state->has_job = 1u;
    state->has_terms = 0u;
}

void club_ask_state_on_terms(club_ask_state *state, const work_club_terms *event) {
    if (state->has_job == 0u || event->lease_seq != state->job.lease_seq ||
        memcmp(event->job_id, state->job.job_id, sizeof event->job_id) != 0) return;
    state->terms = *event;
    state->has_terms = 1u;
}

void club_ask_state_on_question(club_ask_state *state, const ev_head *head, const work_yes_wanted *event) {
    if (event->request_num <= state->last_num) return;
    state->last_num = event->request_num;
    if (state->open != 0u) return;
    state->question = *event;
    state->asked_time_us = head->time_us;
    state->waited_s = 0u;
    state->call = 0u;
    state->open = 1u;
}

void club_ask_state_on_want(club_ask_state *state, const outcall_want *event) {
    if (event->service != CLUB_ASK_SERVICE) return;
    state->call = event->call;
    state->next_call = event->call == UINT32_MAX ? 1u : event->call + 1u;
}

void club_ask_state_on_go(club_ask_state *state, const ev_head *head, const outcall_go *event) {
    if (event->service != CLUB_ASK_SERVICE) return;
    state->flight_seq = head->seq;
    state->flight_call = event->call;
}

void club_ask_state_on_answer(club_ask_state *state, const work_yes_answered *event) {
    if (event->request_num == state->question.request_num) state->open = 0u;
}

void club_ask_state_on_run_ended(club_ask_state *state, const work_run_ended *event) {
    if (event->run_id == state->question.run_id) state->open = 0u;
}

void club_ask_state_on_tick(club_ask_state *state, const clock_tick *event) {
    state->wake_s = 0u;
    if (state->open != 0u) state->waited_s = club_ask_after_tick(state, event);
}

void club_ask_state_on_wake(club_ask_state *state, const clock_wake *event) {
    state->wake_s = clockwake_fold(state->wake_s, event);
}

void club_ask_state_on_started(club_ask_state *state) {
    state->wake_s = 0u;
    state->flight_seq = 0u;
}
