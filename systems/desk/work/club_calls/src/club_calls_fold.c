#include <string.h>

#include "systems/desk/work/club_calls/src/club_calls_internal.h"

void club_calls_state_on_config_set(club_calls_state *state, const ev_head *head, const work_club_config_set *event, ev_bytes tail) {
    club_calls_config_text parts; club_calls_config *cfg = &state->config;
    (void)head;
    if (!club_calls_config_valid(event, tail, &parts)) return;
    memset(cfg, 0, sizeof *cfg);
    cfg->lease_renew_s = event->lease_renew_s; cfg->report_backoff_base_s = event->report_backoff_base_s;
    cfg->report_backoff_max_s = event->report_backoff_max_s; cfg->budget_ms = event->budget_ms;
    cfg->host_bytes = event->host_bytes; cfg->path_bytes = event->path_bytes; cfg->secret_name_bytes = event->secret_name_bytes;
    memcpy(cfg->host, parts.host.ptr, parts.host.len);
    if (parts.path.len > 0u) memcpy(cfg->path, parts.path.ptr, parts.path.len);
    if (parts.secret_name.len > 0u) memcpy(cfg->secret_name, parts.secret_name.ptr, parts.secret_name.len);
    cfg->configured = 1u;
}
void club_calls_state_on_hours_set(club_calls_state *state, const ev_head *head, const work_site_hours_set *event) {
    (void)head; if (event->enabled > 1u || event->start_min_utc > WORK_UTC_MIN_MAX || event->end_min_utc > WORK_UTC_MIN_MAX) return;
    state->work_start_min = event->start_min_utc; state->work_end_min = event->end_min_utc; state->hours_enabled = event->enabled;
}
void club_calls_state_on_locked(club_calls_state *state, const ev_head *head, const work_guest_console_locked *event) {
    (void)head; (void)event; state->console_locked = 1u;
}
void club_calls_state_on_unlocked(club_calls_state *state, const ev_head *head, const guest_console_unlocked *event) {
    (void)head; (void)event; state->console_locked = 0u;
}
void club_calls_state_on_monitor_up(club_calls_state *state, const ev_head *head, const guest_monitor_up *event) {
    (void)head; (void)event; state->monitor_down = 0u;
}
void club_calls_state_on_monitor_down(club_calls_state *state, const ev_head *head, const guest_monitor_down *event) {
    (void)head; (void)event; state->monitor_down = 1u;
}
void club_calls_state_on_site_refused(club_calls_state *state, const ev_head *head, const work_site_start_refused *event) {
    (void)head; (void)event;
    if (state->phase == CLUB_PHASE_STARTING) state->phase = CLUB_PHASE_IDLE;
}
void club_calls_state_on_wake(club_calls_state *state, const ev_head *head, const clock_wake *event) {
    (void)head; state->wake_s = clockwake_fold(state->wake_s, event);
}

void club_calls_state_on_want(club_calls_state *state, const ev_head *head, const outcall_want *event) {
    (void)head;
    if (event->service != CLUB_SERVICE || event->operation < CLUB_OP_CLAIM || event->operation > CLUB_OP_MAX) return;
    state->call_in_flight = 1u; state->active_call = event->call; state->active_op = event->operation;
    state->next_call = event->call == UINT32_MAX ? 1u : event->call + 1u;
    if (event->operation == CLUB_OP_CLAIM) {
        state->phase = CLUB_PHASE_CLAIMING; state->counters.claims_sent = club_calls_inc_u32(state->counters.claims_sent);
    } else if (event->operation == CLUB_OP_REPORT) {
        state->counters.reports_sent = club_calls_inc_u32(state->counters.reports_sent);
        state->report_attempts = club_calls_inc_u32(state->report_attempts);
    } else state->counters.renews_sent = club_calls_inc_u32(state->counters.renews_sent);
}

static uint32_t club_calls_pick_go_slot(const club_calls_state *state) {
    uint32_t chosen = 0u;
    for (uint32_t index = 0u; index < CLUB_GO_SLOTS; index++) {
        if (state->gos[index].used == 0u) return index;
        if (state->gos[index].answered != 0u) chosen = index;
    }
    return chosen;
}

void club_calls_state_on_go(club_calls_state *state, const ev_head *head, const outcall_go *event) {
    club_calls_go_slot *slot;
    if (event->service != CLUB_SERVICE || event->operation < CLUB_OP_CLAIM || event->operation > CLUB_OP_MAX) return;
    slot = &state->gos[club_calls_pick_go_slot(state)];
    memset(slot, 0, sizeof *slot);
    slot->go_seq = head->seq; slot->call = event->call; slot->operation = event->operation; slot->used = 1u;
    if (event->operation == CLUB_OP_RENEW) {
        slot->lease_seq = state->active_job.lease_seq; memcpy(slot->job_id, state->active_job.job_id, WORK_CLUB_ID_BYTES);
    } else if (event->operation == CLUB_OP_REPORT) {
        slot->lease_seq = state->report.head.lease_seq; memcpy(slot->job_id, state->report.head.job_id, WORK_CLUB_ID_BYTES);
    }
}

void club_calls_state_on_result(club_calls_state *state, const ev_head *head, const outcall_result *event) {
    (void)head;
    for (uint32_t index = 0u; index < CLUB_GO_SLOTS; index++) {
        if (state->gos[index].used != 0u && state->gos[index].go_seq == event->go_seq) state->gos[index].answered = 1u;
    }
}

static void club_calls_fold_done_fail(club_calls_state *state, const outcall_done *event) {
    if (event->operation == CLUB_OP_CLAIM) {
        state->phase = CLUB_PHASE_IDLE; state->staged_valid = 0u;
        state->claim_wait_s = club_calls_backoff_delay(&state->config, 0u); state->claim_fresh = 1u;
    } else if (event->operation == CLUB_OP_REPORT) {
        uint32_t retry_s = club_calls_backoff_delay(&state->config, state->report_attempts);
        if (event->retry_after_s > retry_s && event->retry_after_s <= OUTCALL_RETRY_AFTER_MAX) retry_s = event->retry_after_s;
        state->retry_wait_s = retry_s; state->retry_fresh = 1u;
    } else if (event->operation == CLUB_OP_RENEW) {
        state->renew_wait_s = club_calls_effective_base_s(&state->config); state->renew_fresh = 1u;
    }
}

void club_calls_state_on_done(club_calls_state *state, const ev_head *head, const outcall_done *event) {
    (void)head;
    if (event->service != CLUB_SERVICE || event->call != state->active_call) return;
    state->call_in_flight = 0u; state->active_op = 0u;
    for (uint32_t index = 0u; index < CLUB_GO_SLOTS; index++) {
        if (state->gos[index].used != 0u && state->gos[index].call == event->call) memset(&state->gos[index], 0, sizeof state->gos[index]);
    }
    if (event->outcome != OUTCALL_OUTCOME_OK) club_calls_fold_done_fail(state, event);
}

static bool club_calls_job_claimed_ok(const work_club_job_claimed *event, ev_bytes tail) {
    if (event->lease_seq == 0u || event->lease_seq > (uint64_t)INT64_MAX || event->site_id == 0u ||
        event->lease_end_utc <= 0 || event->text_bytes > WORK_CLUB_TEXT_MAX) return false;
    if (club_calls_all_zero(event->job_id, WORK_CLUB_ID_BYTES) || club_calls_all_zero(event->pub_id, WORK_CLUB_ID_BYTES)) return false;
    return event->image_count <= WORK_CLUB_IMAGES_MAX && tail.len == (uint32_t)event->image_count * WORK_CLUB_IMAGE_REF_BYTES;
}

void club_calls_state_on_job_claimed(club_calls_state *state, const ev_head *head, const work_club_job_claimed *event, ev_bytes tail) {
    club_calls_job *job = &state->staged_job;
    (void)head;
    if (!club_calls_job_claimed_ok(event, tail)) return;
    memset(job, 0, sizeof *job);
    memcpy(job->job_id, event->job_id, WORK_CLUB_ID_BYTES); memcpy(job->pub_id, event->pub_id, WORK_CLUB_ID_BYTES);
    memcpy(job->playbook_hash, event->playbook_hash, WORK_CLUB_HASH_BYTES); memcpy(job->content_hash, event->content_hash, WORK_CLUB_HASH_BYTES);
    memcpy(job->text_hash, event->text_hash, WORK_CLUB_HASH_BYTES);
    job->lease_seq = event->lease_seq; job->lease_end_utc = event->lease_end_utc; job->text_bytes = event->text_bytes;
    job->site_id = event->site_id; job->flags = club_calls_u8_of((uint32_t)event->flags & WORK_RUN_FLAG_MASK);
    job->image_count = event->image_count;
    for (uint32_t idx = 0u; idx < event->image_count; idx++)
        memcpy(&job->images[idx], tail.bytes + idx * WORK_CLUB_IMAGE_REF_BYTES, WORK_CLUB_IMAGE_REF_BYTES);
    state->staged_valid = 1u;
}
static bool club_calls_job_content_valid(const work_club_job_content *event, ev_bytes tail) {
    if (event->lease_seq == 0u || event->lease_seq > (uint64_t)INT64_MAX) return false;
    if (event->has_text_blob > 1u || event->committed > 1u) return false;
    return event->image_count <= WORK_CLUB_IMAGES_MAX &&
           tail.len == (uint32_t)event->image_count * WORK_CLUB_IMAGE_REF_BYTES;
}
static void club_calls_promote_content(club_calls_state *state, const work_club_job_content *event) {
    if (state->staged_valid != 0u && state->staged_job.lease_seq == event->lease_seq &&
        memcmp(state->staged_job.job_id, event->job_id, WORK_CLUB_ID_BYTES) == 0) state->active_job = state->staged_job;
    else {
        memset(&state->active_job, 0, sizeof state->active_job);
        memcpy(state->active_job.job_id, event->job_id, WORK_CLUB_ID_BYTES);
        memcpy(state->active_job.pub_id, event->pub_id, WORK_CLUB_ID_BYTES);
        state->active_job.lease_seq = event->lease_seq; state->active_job.site_id = event->site_id;
    }
    state->active_lease_seq = event->lease_seq; state->has_active_job = 1u; state->staged_valid = 0u; state->lease_lost = 0u;
    state->phase = CLUB_PHASE_STARTING; state->counters.claims_job = club_calls_inc_u32(state->counters.claims_job);
}
void club_calls_state_on_job_content(club_calls_state *state, const ev_head *head, const work_club_job_content *event, ev_bytes tail) {
    (void)head;
    if (!club_calls_job_content_valid(event, tail)) return;
    if (event->committed != 0u) {
        club_calls_promote_content(state, event);
        return;
    }
    if (state->staged_valid != 0u && state->staged_job.lease_seq == event->lease_seq &&
        memcmp(state->staged_job.job_id, event->job_id, WORK_CLUB_ID_BYTES) == 0) {
        memcpy(state->staged_job.text_blob_hash, event->text_blob_hash, WORK_CLUB_HASH_BYTES);
        state->staged_job.has_text_blob = event->has_text_blob;
    }
}
void club_calls_state_on_fail_detail(club_calls_state *state, const ev_head *head, const work_club_fail_detail *event) {
    (void)head;
    if (event->lease_seq == 0u || event->lease_seq > (uint64_t)INT64_MAX || event->fail_code < 1u || event->fail_code > WORK_FAIL_MAX) return;
    if (event->blob_slot > WORK_CONTENT_IMAGES_MAX) return;
    state->fail_detail = *event; state->has_fail_detail = 1u;
}
static uint32_t *club_calls_claim_counter(club_calls_counters *counters, uint8_t outcome) {
    if (outcome == WORK_CLUB_CLAIM_EMPTY) return &counters->claims_empty;
    if (outcome == WORK_CLUB_CLAIM_BAD_JOB) return &counters->bad_jobs;
    if (outcome == WORK_CLUB_CLAIM_REFUSED) return &counters->refused_count;
    if (outcome == WORK_CLUB_CLAIM_FAILED) return &counters->transient_fails;
    if (outcome == WORK_CLUB_CLAIM_LEASE_LOST) return &counters->leases_lost;
    return outcome == WORK_CLUB_CLAIM_RENEWED ? &counters->renews_ok : NULL;
}
static bool club_calls_waits_for_next_renew(uint8_t outcome) {
    return outcome == WORK_CLUB_CLAIM_RENEWED || outcome == WORK_CLUB_CLAIM_STOPPED;
}
void club_calls_state_on_claim_done(club_calls_state *state, const ev_head *head, const work_club_claim_done *event) {
    uint32_t *counter = club_calls_claim_counter(&state->counters, event->outcome);
    (void)head;
    if (counter != NULL) *counter = club_calls_inc_u32(*counter);
    if (event->outcome == WORK_CLUB_CLAIM_EMPTY) {
        state->phase = CLUB_PHASE_IDLE; state->claim_wait_s = CLUB_DEFAULT_CLAIM_WAIT_S; state->claim_fresh = 1u;
    } else if (event->outcome == WORK_CLUB_CLAIM_BAD_JOB) {
        state->staged_valid = 0u; state->phase = state->has_report != 0u ? CLUB_PHASE_REPORTING : CLUB_PHASE_IDLE;
    } else if (event->outcome == WORK_CLUB_CLAIM_REFUSED || (event->outcome == WORK_CLUB_CLAIM_FAILED && state->phase == CLUB_PHASE_CLAIMING))
        state->phase = CLUB_PHASE_IDLE;
    else if (event->outcome == WORK_CLUB_CLAIM_LEASE_LOST) state->lease_lost = 1u;
    else if (club_calls_waits_for_next_renew(event->outcome)) {
        state->renew_wait_s = state->config.lease_renew_s;
        state->renew_fresh = 1u;
    }
}
static bool club_calls_report_ranges_ok(const work_club_report_queued *event) {
    if (event->lease_seq == 0u || event->lease_seq > (uint64_t)INT64_MAX) return false;
    if (event->result < WORK_CLUB_RES_LIVE || event->result > WORK_CLUB_RES_STOPPED || event->stop_reason > WORK_CLUB_STOP_MAX) return false;
    return event->submitted <= 1u && event->bad_job <= 1u && event->reason_detail <= WORK_CLUB_REASON_MAX;
}
static bool club_calls_report_queued_ok(const work_club_report_queued *event, ev_bytes tail) {
    uint32_t expected_ev = (uint32_t)event->evidence_count * WORK_CLUB_HASH_BYTES;
    if (!club_calls_report_ranges_ok(event)) return false;
    if (event->evidence_count > WORK_CLUB_EVIDENCE_MAX || event->evidence_bytes != club_calls_u16_of(expected_ev)) return false;
    return event->url_bytes <= WORK_CLUB_URL_MAX && tail.len == (size_t)event->evidence_bytes + event->url_bytes;
}
void club_calls_state_on_report_queued(club_calls_state *state, const ev_head *head, const work_club_report_queued *event, ev_bytes tail) {
    (void)head;
    if (!club_calls_report_queued_ok(event, tail)) return;
    memset(&state->report, 0, sizeof state->report); state->report.head = *event;
    for (uint8_t idx = 0u; idx < event->evidence_count; idx++)
        memcpy(state->report.evidence[idx], tail.bytes + (size_t)idx * WORK_CLUB_HASH_BYTES, WORK_CLUB_HASH_BYTES);
    if (event->url_bytes > 0u) memcpy(state->report.url, tail.bytes + event->evidence_bytes, event->url_bytes);
    state->has_report = 1u; state->phase = CLUB_PHASE_REPORTING; state->staged_valid = 0u;
    state->retry_wait_s = 0u; state->retry_fresh = 1u; state->report_attempts = 0u;
}

void club_calls_state_on_report_done(club_calls_state *state, const ev_head *head, const work_club_report_done *event) {
    (void)head;
    if (event->outcome == WORK_CLUB_REP_ACKED) state->counters.reports_acked = club_calls_inc_u32(state->counters.reports_acked);
    else {
        state->counters.reports_dropped = club_calls_inc_u32(state->counters.reports_dropped);
        if (event->outcome == WORK_CLUB_REP_LEASE_LOST) state->counters.leases_lost = club_calls_inc_u32(state->counters.leases_lost);
        state->counters.refused_count = club_calls_inc_u32(state->counters.refused_count);
    }
    memset(&state->report, 0, sizeof state->report); memset(&state->active_job, 0, sizeof state->active_job);
    memset(&state->fail_detail, 0, sizeof state->fail_detail); state->has_fail_detail = 0u;
    state->has_report = 0u; state->has_active_job = 0u; state->active_lease_seq = 0u; state->report_attempts = 0u;
    state->retry_wait_s = 0u; state->lease_lost = 0u; state->claim_wait_s = 0u; state->claim_fresh = 1u;
    state->phase = state->run_active != 0u ? CLUB_PHASE_RUNNING : CLUB_PHASE_IDLE;
}

void club_calls_state_on_run_wanted(club_calls_state *state, const ev_head *head, const work_run_wanted *event) {
    (void)head;
    if (state->staged_valid == 0u || memcmp(state->staged_job.job_id, event->job_id, WORK_CLUB_ID_BYTES) != 0) return;
    state->active_job = state->staged_job; state->active_lease_seq = state->staged_job.lease_seq;
    state->has_active_job = 1u; state->staged_valid = 0u; state->lease_lost = 0u;
    state->phase = CLUB_PHASE_STARTING; state->counters.claims_job = club_calls_inc_u32(state->counters.claims_job);
}

void club_calls_state_on_run_started(club_calls_state *state, const ev_head *head, const work_run_started *event) {
    (void)head;
    state->run_active = 1u; state->active_run_id = event->run_id; state->submitted = 0u;
    memset(&state->fail_detail, 0, sizeof state->fail_detail); state->has_fail_detail = 0u;
    state->readback_live = 0u; state->evidence_count = 0u; state->url_len = 0u;
    for (uint32_t idx = 0u; idx < WORK_CLUB_EVIDENCE_MAX; idx++) memset(state->evidence[idx], 0, sizeof state->evidence[idx]);
    memset(state->readback_url, 0, sizeof state->readback_url);
    if (state->has_active_job != 0u && memcmp(state->active_job.job_id, event->job_id, WORK_CLUB_ID_BYTES) == 0) {
        state->phase = CLUB_PHASE_RUNNING; state->renew_wait_s = state->config.lease_renew_s; state->renew_fresh = 1u;
    }
}

void club_calls_state_on_gate_opened(club_calls_state *state, const ev_head *head, const work_gate_opened *event) {
    (void)head;
    if (state->run_active != 0u && event->run_id == state->active_run_id) state->submitted = 1u;
}
void club_calls_state_on_rb_started(club_calls_state *state, const ev_head *head, const work_readback_started *event) {
    (void)head;
    if (state->run_active != 0u && event->run_id == state->active_run_id) state->submitted = 1u;
}

static void club_calls_record_frame(club_calls_state *state, const uint8_t hash[WORK_CLUB_HASH_BYTES]) {
    if (state->evidence_count > 0u && memcmp(state->evidence[state->evidence_count - 1u], hash, WORK_CLUB_HASH_BYTES) == 0) return;
    if (state->evidence_count < WORK_CLUB_EVIDENCE_MAX) {
        memcpy(state->evidence[state->evidence_count], hash, WORK_CLUB_HASH_BYTES); state->evidence_count += 1u; return;
    }
    memcpy(state->evidence[WORK_CLUB_EVIDENCE_MAX - 1u], hash, WORK_CLUB_HASH_BYTES);
}

void club_calls_state_on_rb_ended(club_calls_state *state, const ev_head *head, const work_readback_ended *event, ev_bytes tail) {
    (void)head;
    if (state->run_active != 0u && event->run_id != state->active_run_id) return;
    if (event->result == WORK_RB_RES_LIVE) {
        state->readback_live = 1u; state->submitted = 1u;
        if (event->url_bytes > 0u && event->url_bytes <= WORK_CLUB_URL_MAX && tail.len == event->url_bytes &&
            club_calls_url_valid((core_str_t){(const char *)tail.bytes, event->url_bytes})) {
            memcpy(state->readback_url, tail.bytes, event->url_bytes); state->url_len = event->url_bytes;
        }
    } else if (event->result == WORK_RB_RES_UNKNOWN) state->readback_live = 0u;
    club_calls_record_frame(state, event->frame_hash);
}

void club_calls_state_on_frame(club_calls_state *state, const ev_head *head, const work_guest_screen_frame *event) {
    (void)head;
    if (state->run_active != 0u) club_calls_record_frame(state, event->hash);
}
void club_calls_state_on_stop_wanted(club_calls_state *state, const ev_head *head, const work_run_stop_wanted *event) {
    (void)head;
    if (event->reason == WORK_STOP_REQ_NOT_SENDABLE) return;
    if (state->has_active_job != 0u && memcmp(state->active_job.job_id, event->job_id, WORK_CLUB_ID_BYTES) == 0) state->lease_lost = 1u;
}
void club_calls_tick_timer(uint32_t *wait_s, uint8_t *fresh, uint64_t advance) {
    if (*fresh != 0u) {
        *fresh = 0u;
        return;
    }
    *wait_s = club_calls_sat_sub_u32(*wait_s, advance);
}
void club_calls_state_on_run_ended(club_calls_state *state, const ev_head *head, const work_run_ended *event) {
    (void)head;
    if (event->run_id == state->active_run_id) state->run_active = 0u;
    if (state->phase == CLUB_PHASE_RUNNING && state->lease_lost != 0u) {
        state->has_active_job = 0u; state->active_lease_seq = 0u; state->lease_lost = 0u;
        state->phase = CLUB_PHASE_IDLE; state->claim_wait_s = 0u; state->claim_fresh = 1u;
    }
}
void club_calls_state_on_tick(club_calls_state *state, const ev_head *head, const clock_tick *event) {
    uint64_t advance = (uint64_t)1u + (uint64_t)event->missed;
    state->last_tick_time_us = head->time_us; state->wake_s = 0u;
    club_calls_tick_timer(&state->retry_wait_s, &state->retry_fresh, advance);
    club_calls_tick_timer(&state->claim_wait_s, &state->claim_fresh, advance);
    club_calls_tick_timer(&state->renew_wait_s, &state->renew_fresh, advance);
}
void club_calls_state_on_started(club_calls_state *state, const ev_head *head, const ev_started *event) {
    (void)head; (void)event;
    state->console_locked = 1u; state->monitor_down = 1u; state->call_in_flight = 0u; state->active_op = 0u;
    state->staged_valid = 0u; state->wake_s = 0u;
    memset(state->gos, 0, sizeof state->gos);
    if (state->has_report != 0u) {
        state->phase = CLUB_PHASE_REPORTING;
        state->retry_wait_s = 0u;
        state->retry_fresh = 1u;
    } else if (state->phase == CLUB_PHASE_CLAIMING || state->phase == CLUB_PHASE_STARTING) {
        state->phase = CLUB_PHASE_IDLE; state->claim_wait_s = 0u; state->claim_fresh = 1u;
    }
}
