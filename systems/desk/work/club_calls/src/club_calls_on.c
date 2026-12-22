#include <string.h>

#include "systems/desk/work/club_calls/src/club_calls_internal.h"

typedef struct club_calls_wake_snap {
    uint32_t lease_renew_s, retry_wait_s, claim_wait_s, renew_wait_s;
    uint8_t configured, call_in_flight, phase, has_report, run_active, lease_lost;
    uint8_t console_locked, retry_fresh, claim_fresh, renew_fresh, hours_allow, monitor_down;
} club_calls_wake_snap;

static club_calls_wake_snap club_calls_snap_of(const club_calls_state *state, int64_t time_us) {
    return (club_calls_wake_snap){
        .lease_renew_s = state->config.lease_renew_s, .retry_wait_s = state->retry_wait_s,
        .claim_wait_s = state->claim_wait_s, .renew_wait_s = state->renew_wait_s,
        .configured = state->config.configured, .call_in_flight = state->call_in_flight, .phase = state->phase,
        .has_report = state->has_report, .run_active = state->run_active, .lease_lost = state->lease_lost,
        .console_locked = state->console_locked, .retry_fresh = state->retry_fresh, .claim_fresh = state->claim_fresh,
        .renew_fresh = state->renew_fresh, .hours_allow = club_calls_hours_allow(state, time_us) ? 1u : 0u, .monitor_down = state->monitor_down};
}
static clockwake_need club_calls_snap_wait(uint32_t wait_s, uint8_t fresh) {
    uint32_t seconds = (fresh != 0u || wait_s == 0u) ? 1u : wait_s;
    return (clockwake_need){.seconds = seconds > CLOCKWAKE_DATA_MAX_S ? CLOCKWAKE_DATA_MAX_S : seconds, .data_time = true};
}
static clockwake_need club_calls_need_idle(const club_calls_wake_snap *snap) {
    if (snap->phase != CLUB_PHASE_IDLE || snap->console_locked != 0u || snap->monitor_down != 0u || snap->run_active != 0u)
        return (clockwake_need){.seconds = 0u, .data_time = false};
    return snap->hours_allow != 0u ? club_calls_snap_wait(snap->claim_wait_s, snap->claim_fresh)
                                   : (clockwake_need){.seconds = CLOCKWAKE_UNKNOWN_S, .data_time = true};
}
static clockwake_need club_calls_need_snap(const club_calls_wake_snap *snap) {
    if (snap->configured == 0u || snap->call_in_flight != 0u) return (clockwake_need){.seconds = 0u, .data_time = false};
    if (snap->phase == CLUB_PHASE_REPORTING && snap->has_report != 0u) return club_calls_snap_wait(snap->retry_wait_s, snap->retry_fresh);
    if (snap->phase == CLUB_PHASE_RUNNING && snap->run_active != 0u && snap->lease_renew_s > 0u && snap->lease_lost == 0u)
        return club_calls_snap_wait(snap->renew_wait_s, snap->renew_fresh);
    return club_calls_need_idle(snap);
}
clockwake_need club_calls_need(const club_calls_state *state, int64_t time_us) {
    club_calls_wake_snap snap;
    if (state == NULL) return (clockwake_need){.seconds = 0u, .data_time = false};
    snap = club_calls_snap_of(state, time_us);
    return club_calls_need_snap(&snap);
}
static void club_calls_fill_report_head(const club_calls_state *state, const club_calls_report_spec *spec, work_club_report_queued *event) {
    uint8_t ev_count = spec->include_evidence != 0u ? state->evidence_count : 0u;
    uint16_t url_len = (spec->result == WORK_CLUB_RES_LIVE && spec->include_evidence != 0u) ? state->url_len : 0u;
    if (ev_count > WORK_CLUB_EVIDENCE_MAX) ev_count = WORK_CLUB_EVIDENCE_MAX;
    if (url_len > WORK_CLUB_URL_MAX) url_len = 0u;
    *event = (work_club_report_queued){
        .lease_seq = spec->lease_seq, .run_id = spec->run_id,
        .evidence_bytes = club_calls_u16_of((uint32_t)ev_count * WORK_CLUB_HASH_BYTES), .url_bytes = url_len,
        .result = spec->result, .stop_reason = spec->stop_reason, .submitted = spec->submitted,
        .evidence_count = ev_count, .bad_job = spec->bad_job, .reason_detail = spec->reason_detail};
    memcpy(event->job_id, spec->job_id, WORK_CLUB_ID_BYTES); memcpy(event->pub_id, spec->pub_id, WORK_CLUB_ID_BYTES);
}
static bool club_calls_emit_report_event(const club_calls_state *state, const club_calls_report_spec *spec, ev_out *out) {
    work_club_report_queued event; unsigned char *tail;
    club_calls_fill_report_head(state, spec, &event);
    tail = club_calls_emit_report_queued(out, &event, (uint32_t)event.evidence_bytes + event.url_bytes);
    if (tail == NULL) return false;
    for (uint8_t index = 0u; index < event.evidence_count; index++)
        memcpy(tail + (size_t)index * WORK_CLUB_HASH_BYTES, state->evidence[index], WORK_CLUB_HASH_BYTES);
    if (event.url_bytes > 0u) memcpy(tail + event.evidence_bytes, state->readback_url, event.url_bytes);
    ev_commit(out); return true;
}
static void club_calls_post_report_wake(const club_calls_state *state, int64_t time_us, ev_out *out) {
    club_calls_wake_snap snap = club_calls_snap_of(state, time_us);
    snap.phase = CLUB_PHASE_REPORTING; snap.has_report = 1u; snap.retry_wait_s = 0u; snap.retry_fresh = 1u;
    (void)clockwake_after_step(out, CLUB_SLOT_CLOCK_WAKE, club_calls_need_snap(&snap), state->wake_s);
}
static bool club_calls_wait_due(uint32_t wait_s, uint8_t fresh, uint64_t advance) {
    return fresh == 0u && club_calls_sat_sub_u32(wait_s, advance) == 0u;
}
static bool club_calls_claim_due(const club_calls_state *state, int64_t time_us, uint64_t advance) {
    return state->phase == CLUB_PHASE_IDLE && state->console_locked == 0u && state->monitor_down == 0u &&
           state->run_active == 0u && club_calls_hours_allow(state, time_us) &&
           club_calls_wait_due(state->claim_wait_s, state->claim_fresh, advance);
}
static uint16_t club_calls_pick_tick_op(const club_calls_state *state, int64_t time_us, uint64_t advance) {
    if (state->phase == CLUB_PHASE_REPORTING && state->has_report != 0u)
        return club_calls_wait_due(state->retry_wait_s, state->retry_fresh, advance) ? CLUB_OP_REPORT : 0u;
    if (state->phase == CLUB_PHASE_RUNNING && state->run_active != 0u && state->config.lease_renew_s > 0u && state->lease_lost == 0u)
        return club_calls_wait_due(state->renew_wait_s, state->renew_fresh, advance) ? CLUB_OP_RENEW : 0u;
    return club_calls_claim_due(state, time_us, advance) ? CLUB_OP_CLAIM : 0u;
}

void club_calls_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    const club_calls_state *state = club_calls_read_state(view);
    uint64_t advance = (uint64_t)1u + event->missed;
    uint16_t operation;
    club_calls_wake_snap snap;
    if (state == NULL || state->config.configured == 0u || state->call_in_flight != 0u) return;
    operation = club_calls_pick_tick_op(state, head->time_us, advance);
    if (operation != 0u) {
        outcall_want want = {.call = club_calls_next_call_id(state), .service = CLUB_SERVICE, .operation = operation,
                             .budget_ms = club_calls_effective_budget_ms(&state->config), .attempts_max = 1u};
        (void)club_calls_emit_want(out, &want);
    }
    snap = club_calls_snap_of(state, head->time_us);
    if (operation != 0u) snap.call_in_flight = 1u;
    else club_calls_tick_timer(&snap.retry_wait_s, &snap.retry_fresh, advance);
    club_calls_tick_timer(&snap.claim_wait_s, &snap.claim_fresh, advance);
    club_calls_tick_timer(&snap.renew_wait_s, &snap.renew_fresh, advance);
    (void)clockwake_after_tick(out, CLUB_SLOT_CLOCK_WAKE, club_calls_need_snap(&snap), event);
}

void club_calls_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out) {
    const club_calls_state *state = club_calls_read_state(view);
    club_calls_wake_snap snap;
    (void)head; (void)event;
    if (state == NULL) return;
    snap = club_calls_snap_of(state, 0);
    snap.console_locked = 1u; snap.call_in_flight = 0u;
    if (snap.has_report != 0u) {
        snap.phase = CLUB_PHASE_REPORTING;
        snap.retry_wait_s = 0u;
        snap.retry_fresh = 1u;
    } else if (snap.phase == CLUB_PHASE_CLAIMING || snap.phase == CLUB_PHASE_STARTING) {
        snap.phase = CLUB_PHASE_IDLE; snap.claim_wait_s = 0u; snap.claim_fresh = 1u;
    }
    (void)clockwake_after_start(out, CLUB_SLOT_CLOCK_WAKE, club_calls_need_snap(&snap));
}

void club_calls_on_config_set(const ev_view *view, const ev_head *head, const work_club_config_set *event, ev_out *out) {
    const club_calls_state *state = club_calls_read_state(view);
    club_calls_config_text parts;
    club_calls_wake_snap snap;
    ev_bytes tail = {0};
    if (state == NULL) return;
    tail.bytes = ev_view_tail(view, &tail.len);
    snap = club_calls_snap_of(state, head->time_us);
    if (club_calls_config_valid(event, tail, &parts)) {
        snap.configured = 1u;
        snap.lease_renew_s = event->lease_renew_s;
    }
    (void)clockwake_after_step(out, CLUB_SLOT_CLOCK_WAKE, club_calls_need_snap(&snap), state->wake_s);
}

static void club_calls_emit_go_result(ev_out *out, uint64_t go_seq, uint32_t outcome, const club_calls_req_out *built) {
    unsigned char *tail;
    if (outcome != OUTCALL_OUTCOME_OK) {
        outcall_result refused = {.go_seq = go_seq, .outcome = club_calls_u8_of(outcome), .exchanged = 0u};
        (void)club_calls_emit_result(out, &refused); return;
    }
    tail = club_calls_emit_request(out, &built->fixed, built->tail_bytes);
    if (tail == NULL) return;
    if (built->tail_bytes > 0u) memcpy(tail, built->tail, built->tail_bytes);
    ev_commit(out);
}

void club_calls_on_go(const ev_view *view, const ev_head *head, const outcall_go *event, ev_out *out) {
    const club_calls_state *state = club_calls_read_state(view);
    uint32_t room_bytes = 0u;
    unsigned char *room = ev_scratch(out, &room_bytes);
    club_calls_req_in input = {.state = state, .head = head, .event = event};
    club_calls_req_out built;
    uint32_t outcome;
    if (state == NULL || event->service != CLUB_SERVICE || room == NULL ||
        room_bytes < (uint32_t)CLUB_REQ_ARENA_BYTES + CLUB_REQ_TAIL_MAX) return;
    built = (club_calls_req_out){.tail = room + CLUB_REQ_ARENA_BYTES, .tail_cap = CLUB_REQ_TAIL_MAX};
    outcome = club_calls_build_request(&input, room, CLUB_REQ_ARENA_BYTES, &built);
    club_calls_emit_go_result(out, head->seq, outcome, &built);
}

static const club_calls_go_slot *club_calls_find_go(const club_calls_state *state, uint64_t go_seq) {
    for (uint32_t index = 0u; index < CLUB_GO_SLOTS; index++) {
        if (state->gos[index].used != 0u && state->gos[index].answered == 0u && state->gos[index].go_seq == go_seq) return &state->gos[index];
    }
    return NULL;
}

static core_str_t club_calls_body_of(const ev_view *view, const outcall_answered_headers *event) {
    uint32_t bytes = 0u;
    uint32_t plain_sum = (uint32_t)event->plain_bytes_1 + event->plain_bytes_2 + event->plain_bytes_3 + event->plain_bytes_4;
    const unsigned char *ptr;
    if (event->in_blob != 0u) {
        ptr = ev_view_blob(view, event->blob_hash, &bytes);
        return (ptr == NULL || bytes == 0u) ? (core_str_t){NULL, 0u} : (core_str_t){(const char *)ptr, bytes};
    }
    ptr = ev_view_tail(view, &bytes);
    return (ptr == NULL || plain_sum > bytes || bytes - plain_sum < event->body_bytes)
               ? (core_str_t){NULL, 0u} : (core_str_t){(const char *)(ptr + plain_sum), event->body_bytes};
}

static void club_calls_emit_staged_job(const club_calls_job *job, ev_out *out) {
    work_club_job_claimed claimed = {.lease_seq = job->lease_seq, .lease_end_utc = job->lease_end_utc,
                                     .text_bytes = job->text_bytes, .site_id = job->site_id,
                                     .flags = job->flags, .image_count = job->image_count};
    uint32_t tail_bytes = (uint32_t)job->image_count * WORK_CLUB_IMAGE_REF_BYTES;
    unsigned char *tail;
    memcpy(claimed.job_id, job->job_id, WORK_CLUB_ID_BYTES); memcpy(claimed.pub_id, job->pub_id, WORK_CLUB_ID_BYTES);
    memcpy(claimed.playbook_hash, job->playbook_hash, WORK_CLUB_HASH_BYTES);
    memcpy(claimed.content_hash, job->content_hash, WORK_CLUB_HASH_BYTES);
    memcpy(claimed.text_hash, job->text_hash, WORK_CLUB_HASH_BYTES);
    tail = club_calls_emit_job_claimed(out, &claimed, tail_bytes);
    if (tail == NULL) return;
    if (tail_bytes > 0u) memcpy(tail, job->images, tail_bytes);
    ev_commit(out);
}

static void club_calls_emit_content_ev(const club_calls_job *job, uint8_t committed, ev_out *out) {
    work_club_job_content event = {.lease_seq = job->lease_seq, .text_bytes = job->text_bytes, .site_id = job->site_id,
        .flags = job->flags, .has_text_blob = job->has_text_blob, .image_count = job->image_count, .committed = committed};
    uint32_t tail_bytes = (uint32_t)job->image_count * WORK_CLUB_IMAGE_REF_BYTES;
    unsigned char *tail;
    memcpy(event.job_id, job->job_id, WORK_CLUB_ID_BYTES); memcpy(event.pub_id, job->pub_id, WORK_CLUB_ID_BYTES);
    memcpy(event.playbook_hash, job->playbook_hash, WORK_CLUB_HASH_BYTES); memcpy(event.content_hash, job->content_hash, WORK_CLUB_HASH_BYTES);
    memcpy(event.text_blob_hash, job->text_blob_hash, WORK_CLUB_HASH_BYTES);
    tail = club_calls_emit_job_content(out, &event, tail_bytes);
    if (tail == NULL) return;
    if (tail_bytes > 0u) memcpy(tail, job->images, tail_bytes);
    ev_commit(out);
}
static void club_calls_dispatch_answered(const club_calls_parse_in *input, club_calls_parse_out *parsed, ev_out *out) {
    if (!club_calls_parse_answer(input, parsed)) return;
    if (parsed->has_job != 0u) {
        club_calls_emit_staged_job(&parsed->job, out);
        if (parsed->job.has_text_blob != 0u || parsed->job.image_count > 0u) club_calls_emit_content_ev(&parsed->job, 0u, out);
    }
    (void)club_calls_emit_result(out, &parsed->result);
}

void club_calls_on_answered(const ev_view *view, const ev_head *head, const outcall_answered_headers *event, ev_out *out) {
    const club_calls_state *state = club_calls_read_state(view);
    const club_calls_go_slot *slot = state == NULL ? NULL : club_calls_find_go(state, event->go_seq);
    uint32_t scratch_bytes = 0u;
    void *raw = ev_scratch(out, &scratch_bytes);
    club_calls_parse_in input = {.event = event, .body = club_calls_body_of(view, event), .scratch_cap = CLUB_PARSE_WORK_BYTES};
    club_calls_parse_out *parsed;
    unsigned char *work_room;
    (void)head;
    if (slot == NULL || raw == NULL || scratch_bytes < CLUB_SCRATCH_BYTES) return;
    parsed = raw; work_room = raw;
    input.scratch = work_room + CLUB_PARSE_OUT_ROOM; input.operation = slot->operation;
    club_calls_dispatch_answered(&input, parsed, out);
}

static void club_calls_emit_claim_done_ev(ev_out *out, uint64_t lease_seq, uint32_t status, uint8_t outcome) {
    work_club_claim_done claim_ev = {.lease_seq = lease_seq, .http_status = status, .outcome = outcome};
    (void)club_calls_emit_claim_done(out, &claim_ev);
}

static uint8_t club_calls_rep_refusal_code(uint8_t verdict) {
    if (verdict == CLUB_VERDICT_LEASE_LOST) return WORK_CLUB_REP_LEASE_LOST;
    if (verdict == CLUB_VERDICT_JOB_UNKNOWN) return WORK_CLUB_REP_JOB_UNKNOWN;
    return verdict == CLUB_VERDICT_NOT_ALLOWED ? WORK_CLUB_REP_NOT_ALLOWED : 0u;
}

static void club_calls_claim_emit_wanted(const club_calls_job *job, ev_out *out) {
    work_run_wanted wanted = {.site_id = job->site_id, .flags = job->flags};
    memcpy(wanted.job_id, job->job_id, WORK_CLUB_ID_BYTES); memcpy(wanted.pub_id, job->pub_id, WORK_CLUB_ID_BYTES);
    memcpy(wanted.playbook_hash, job->playbook_hash, WORK_CLUB_HASH_BYTES);
    memcpy(wanted.content_hash, job->content_hash, WORK_CLUB_HASH_BYTES);
    (void)club_calls_emit_run_wanted(out, &wanted);
}

static void club_calls_claim_emit_bad(const club_calls_state *state, const outcall_done *event,
                                      const club_calls_done_arg *arg, ev_out *out) {
    club_calls_emit_claim_done_ev(out, arg->lease_seq, event->http_status, WORK_CLUB_CLAIM_BAD_JOB);
    if (arg->has_bad_ids == 0u) return;
    club_calls_report_spec spec = {.lease_seq = arg->lease_seq, .result = WORK_CLUB_RES_FAILED, .bad_job = 1u};
    memcpy(spec.job_id, arg->job_id, WORK_CLUB_ID_BYTES);
    (void)club_calls_emit_report_event(state, &spec, out);
}

static bool club_calls_claim_matches_staged(const club_calls_state *state, const club_calls_done_arg *arg) {
    return arg->verdict == CLUB_VERDICT_JOB && state->staged_valid != 0u &&
           state->staged_job.lease_seq == arg->lease_seq &&
           memcmp(state->staged_job.job_id, arg->job_id, WORK_CLUB_ID_BYTES) == 0;
}

static void club_calls_handle_claim_done(const club_calls_state *state, const outcall_done *event,
                                         const club_calls_done_arg *arg, ev_out *out) {
    bool is_ok = event->outcome == OUTCALL_OUTCOME_OK;
    if (is_ok && arg->verdict == CLUB_VERDICT_NO_JOB) {
        club_calls_emit_claim_done_ev(out, 0u, event->http_status, WORK_CLUB_CLAIM_EMPTY); return;
    }
    if (is_ok && club_calls_claim_matches_staged(state, arg)) {
        if (state->staged_job.has_text_blob != 0u || state->staged_job.image_count > 0u) club_calls_emit_content_ev(&state->staged_job, 1u, out);
        else club_calls_claim_emit_wanted(&state->staged_job, out);
        return;
    }
    if (arg->verdict == CLUB_VERDICT_BAD_JOB) {
        club_calls_claim_emit_bad(state, event, arg, out);
        return;
    }
    club_calls_emit_claim_done_ev(out, 0u, event->http_status,
        (event->outcome == OUTCALL_OUTCOME_REFUSED || event->outcome == OUTCALL_OUTCOME_UNAUTHORIZED)
            ? WORK_CLUB_CLAIM_REFUSED : WORK_CLUB_CLAIM_FAILED);
}

static void club_calls_handle_report_done(const club_calls_state *state, const outcall_done *event,
                                          const club_calls_done_arg *arg, ev_out *out) {
    uint8_t ref_code = club_calls_rep_refusal_code(arg->verdict);
    work_club_report_done done = {.lease_seq = state->report.head.lease_seq, .result = state->report.head.result};
    if (state->has_report == 0u) return;
    if (event->outcome == OUTCALL_OUTCOME_OK && arg->verdict == CLUB_VERDICT_ACKED) done.outcome = WORK_CLUB_REP_ACKED;
    else if (ref_code != 0u) done.outcome = ref_code;
    else if (event->outcome == OUTCALL_OUTCOME_UNAUTHORIZED) done.outcome = WORK_CLUB_REP_NOT_ALLOWED;
    else return;
    memcpy(done.job_id, state->report.head.job_id, WORK_CLUB_ID_BYTES);
    memcpy(done.pub_id, state->report.head.pub_id, WORK_CLUB_ID_BYTES);
    (void)club_calls_emit_report_done(out, &done);
}

static void club_calls_emit_stop(const club_calls_state *state, uint8_t reason, ev_out *out) {
    work_run_stop_wanted stop = {.lease_seq = state->active_job.lease_seq, .run_id = state->active_run_id, .reason = reason};
    memcpy(stop.job_id, state->active_job.job_id, WORK_CLUB_ID_BYTES);
    memcpy(stop.pub_id, state->active_job.pub_id, WORK_CLUB_ID_BYTES);
    (void)club_calls_emit_stop_wanted(out, &stop);
}

static void club_calls_renew_not_sendable(const club_calls_state *state, const outcall_done *event,
                                          const club_calls_done_arg *arg, ev_out *out) {
    work_club_claim_done claim_ev = {.lease_seq = state->active_job.lease_seq, .http_status = event->http_status,
                                     .outcome = WORK_CLUB_CLAIM_STOPPED, .detail = arg->bad_detail};
    (void)club_calls_emit_claim_done(out, &claim_ev);
    club_calls_emit_stop(state, WORK_STOP_REQ_NOT_SENDABLE, out);
}

static void club_calls_handle_renew_done(const club_calls_state *state, const outcall_done *event,
                                         const club_calls_done_arg *arg, ev_out *out) {
    uint8_t ref_code = club_calls_rep_refusal_code(arg->verdict);
    if (event->outcome == OUTCALL_OUTCOME_OK && arg->verdict == CLUB_VERDICT_RENEWED) {
        club_calls_emit_claim_done_ev(out, state->active_job.lease_seq, event->http_status, WORK_CLUB_CLAIM_RENEWED);
        return;
    }
    if (arg->verdict == CLUB_VERDICT_NOT_SENDABLE) {
        club_calls_renew_not_sendable(state, event, arg, out);
        return;
    }
    if (ref_code == 0u && event->outcome != OUTCALL_OUTCOME_UNAUTHORIZED) return;
    club_calls_emit_claim_done_ev(out, state->active_job.lease_seq, event->http_status, WORK_CLUB_CLAIM_LEASE_LOST);
    club_calls_emit_stop(state, ref_code == WORK_CLUB_REP_JOB_UNKNOWN ? WORK_STOP_REQ_JOB_UNKNOWN
        : (ref_code == WORK_CLUB_REP_NOT_ALLOWED ? WORK_STOP_REQ_NOT_ALLOWED : WORK_STOP_REQ_LEASE_LOST), out);
}

static void club_calls_snap_done_claim(const club_calls_state *state, const outcall_done *event,
                                       const club_calls_done_arg *arg, club_calls_wake_snap *snap) {
    if (event->outcome == OUTCALL_OUTCOME_OK && arg->verdict == CLUB_VERDICT_NO_JOB) {
        snap->phase = CLUB_PHASE_IDLE; snap->claim_wait_s = CLUB_DEFAULT_CLAIM_WAIT_S; snap->claim_fresh = 1u;
    } else if (event->outcome == OUTCALL_OUTCOME_OK && arg->verdict == CLUB_VERDICT_JOB) {
        snap->phase = CLUB_PHASE_STARTING;
    } else if (arg->verdict == CLUB_VERDICT_BAD_JOB && arg->has_bad_ids != 0u) {
        snap->phase = CLUB_PHASE_REPORTING; snap->has_report = 1u; snap->retry_wait_s = 0u; snap->retry_fresh = 1u;
    } else {
        snap->phase = CLUB_PHASE_IDLE; snap->claim_wait_s = club_calls_backoff_delay(&state->config, 0u); snap->claim_fresh = 1u;
    }
}

static void club_calls_snap_done_report(const club_calls_state *state, const outcall_done *event,
                                        uint8_t verdict, club_calls_wake_snap *snap) {
    uint8_t ref_code = club_calls_rep_refusal_code(verdict);
    bool cleared = (event->outcome == OUTCALL_OUTCOME_OK && verdict == CLUB_VERDICT_ACKED) ||
                   ref_code != 0u || event->outcome == OUTCALL_OUTCOME_UNAUTHORIZED;
    if (cleared) {
        snap->has_report = 0u; snap->phase = snap->run_active != 0u ? CLUB_PHASE_RUNNING : CLUB_PHASE_IDLE;
        snap->claim_wait_s = 0u; snap->claim_fresh = 1u;
    } else if (event->outcome != OUTCALL_OUTCOME_OK) {
        uint32_t retry_s = club_calls_backoff_delay(&state->config, state->report_attempts);
        if (event->retry_after_s > retry_s && event->retry_after_s <= OUTCALL_RETRY_AFTER_MAX) retry_s = event->retry_after_s;
        snap->retry_wait_s = retry_s; snap->retry_fresh = 1u;
    }
}

static void club_calls_snap_done_renew(const club_calls_state *state, const outcall_done *event,
                                       uint8_t verdict, club_calls_wake_snap *snap) {
    uint8_t ref_code = club_calls_rep_refusal_code(verdict);
    if ((event->outcome == OUTCALL_OUTCOME_OK && verdict == CLUB_VERDICT_RENEWED) || verdict == CLUB_VERDICT_NOT_SENDABLE) {
        snap->renew_wait_s = state->config.lease_renew_s; snap->renew_fresh = 1u;
    } else if (ref_code != 0u || event->outcome == OUTCALL_OUTCOME_UNAUTHORIZED) {
        snap->lease_lost = 1u;
    } else if (event->outcome != OUTCALL_OUTCOME_OK) {
        snap->renew_wait_s = club_calls_effective_base_s(&state->config); snap->renew_fresh = 1u;
    }
}

void club_calls_on_done(const ev_view *view, const ev_head *head, const outcall_done *event, ev_out *out) {
    const club_calls_state *state = club_calls_read_state(view);
    club_calls_done_arg arg;
    club_calls_wake_snap snap;
    if (state == NULL || event->service != CLUB_SERVICE || event->call != state->active_call) return;
    memcpy(&arg, event->done_arg, sizeof arg);
    snap = club_calls_snap_of(state, head->time_us); snap.call_in_flight = 0u;
    if (event->operation == CLUB_OP_CLAIM) {
        club_calls_handle_claim_done(state, event, &arg, out); club_calls_snap_done_claim(state, event, &arg, &snap);
    } else if (event->operation == CLUB_OP_REPORT) {
        club_calls_handle_report_done(state, event, &arg, out); club_calls_snap_done_report(state, event, arg.verdict, &snap);
    } else if (event->operation == CLUB_OP_RENEW) {
        club_calls_handle_renew_done(state, event, &arg, out); club_calls_snap_done_renew(state, event, arg.verdict, &snap);
    }
    (void)clockwake_after_step(out, CLUB_SLOT_CLOCK_WAKE, club_calls_need_snap(&snap), state->wake_s);
}

static void club_calls_emit_job_report(const club_calls_state *state, int64_t time_us, club_calls_report_spec *spec, ev_out *out) {
    memcpy(spec->job_id, state->active_job.job_id, WORK_CLUB_ID_BYTES);
    memcpy(spec->pub_id, state->active_job.pub_id, WORK_CLUB_ID_BYTES);
    spec->lease_seq = state->active_job.lease_seq;
    if (club_calls_emit_report_event(state, spec, out)) club_calls_post_report_wake(state, time_us, out);
}

static void club_calls_end_lease_lost(const club_calls_state *state, int64_t time_us, uint32_t run_id, ev_out *out) {
    club_calls_wake_snap snap = club_calls_snap_of(state, time_us);
    if (run_id == state->active_run_id) snap.run_active = 0u;
    snap.lease_lost = 0u; snap.phase = CLUB_PHASE_IDLE; snap.claim_wait_s = 0u; snap.claim_fresh = 1u;
    (void)clockwake_after_step(out, CLUB_SLOT_CLOCK_WAKE, club_calls_need_snap(&snap), state->wake_s);
}

static uint8_t club_calls_stopped_reason(const work_run_ended *event) {
    if (event->result == WORK_RESULT_DONE) return WORK_CLUB_STOP_PRECOND;
    if (event->result == WORK_RESULT_WAITS_PERSON && event->stop_reason == WORK_STOP_NONE) return WORK_CLUB_STOP_GATE;
    return club_calls_map_run_stop(event->stop_reason);
}

static void club_calls_classify_run_end(const club_calls_state *state, const work_run_ended *event, club_calls_report_spec *spec) {
    if (event->result == WORK_RESULT_DONE && (state->active_job.flags & WORK_RUN_FLAG_DRY_RUN) != 0u) {
        spec->result = WORK_CLUB_RES_STOPPED; spec->stop_reason = WORK_CLUB_STOP_PRECOND; spec->reason_detail = WORK_CLUB_REASON_DRY_RUN;
    } else if (event->result == WORK_RESULT_DONE && state->readback_live != 0u) {
        spec->result = WORK_CLUB_RES_LIVE; spec->submitted = 1u;
    } else if (event->result == WORK_RESULT_UNKNOWN || state->submitted != 0u) {
        spec->result = WORK_CLUB_RES_UNKNOWN; spec->submitted = 1u;
        spec->stop_reason = event->stop_reason == WORK_STOP_NONE ? WORK_CLUB_STOP_NONE : club_calls_map_run_stop(event->stop_reason);
    } else {
        spec->result = WORK_CLUB_RES_STOPPED; spec->stop_reason = club_calls_stopped_reason(event);
    }
}

void club_calls_on_run_ended(const ev_view *view, const ev_head *head, const work_run_ended *event, ev_out *out) {
    const club_calls_state *state = club_calls_read_state(view);
    club_calls_report_spec spec = {.run_id = event->run_id, .include_evidence = 1u};
    if (state == NULL || state->has_active_job == 0u) return;
    if (state->lease_lost != 0u) {
        club_calls_end_lease_lost(state, head->time_us, event->run_id, out);
        return;
    }
    if (memcmp(state->active_job.job_id, event->job_id, WORK_CLUB_ID_BYTES) != 0) return;
    club_calls_classify_run_end(state, event, &spec);
    club_calls_emit_job_report(state, head->time_us, &spec, out);
}
void club_calls_on_content_failed(const ev_view *view, const ev_head *head, const work_content_failed *event, ev_out *out) {
    const club_calls_state *state = club_calls_read_state(view);
    club_calls_report_spec spec = {.result = WORK_CLUB_RES_FAILED, .stop_reason = WORK_CLUB_STOP_PRECOND};
    if (state == NULL || state->has_active_job == 0u || event->lease_seq != state->active_job.lease_seq) return;
    if (memcmp(state->active_job.job_id, event->job_id, WORK_CLUB_ID_BYTES) != 0) return;
    club_calls_emit_job_report(state, head->time_us, &spec, out);
}

void club_calls_on_site_refused(const ev_view *view, const ev_head *head, const work_site_start_refused *event, ev_out *out) {
    const club_calls_state *state = club_calls_read_state(view);
    uint16_t site_id = club_calls_u16_of((uint32_t)event->site_key[0] | ((uint32_t)event->site_key[1] << 8u));
    club_calls_report_spec spec = {.result = WORK_CLUB_RES_STOPPED, .stop_reason = WORK_CLUB_STOP_PRECOND,
                                   .reason_detail = club_calls_map_site_refuse(event->reason)};
    if (state != NULL && state->phase == CLUB_PHASE_STARTING && state->has_active_job != 0u && site_id == state->active_job.site_id) {
        club_calls_emit_job_report(state, head->time_us, &spec, out);
    }
}

void club_calls_on_rejected(const ev_view *view, const ev_head *head, const work_rejected *event, ev_out *out) {
    const club_calls_state *state = club_calls_read_state(view);
    club_calls_report_spec spec = {.result = WORK_CLUB_RES_STOPPED, .stop_reason = club_calls_map_reject(event->reason)};
    if (state != NULL && state->phase == CLUB_PHASE_STARTING && state->has_active_job != 0u &&
        (event->run_id == 0u || event->run_id == state->active_run_id)) {
        club_calls_emit_job_report(state, head->time_us, &spec, out);
    }
}

void club_calls_on_unlocked(const ev_view *view, const ev_head *head, const guest_console_unlocked *event, ev_out *out) {
    const club_calls_state *state = club_calls_read_state(view);
    club_calls_wake_snap snap;
    (void)event;
    if (state == NULL) return;
    snap = club_calls_snap_of(state, head->time_us);
    snap.console_locked = 0u;
    (void)clockwake_after_step(out, CLUB_SLOT_CLOCK_WAKE, club_calls_need_snap(&snap), state->wake_s);
}

void club_calls_on_monitor_up(const ev_view *view, const ev_head *head, const guest_monitor_up *event, ev_out *out) {
    const club_calls_state *state = club_calls_read_state(view);
    club_calls_wake_snap snap;
    (void)event;
    if (state == NULL) return;
    snap = club_calls_snap_of(state, head->time_us);
    snap.monitor_down = 0u;
    (void)clockwake_after_step(out, CLUB_SLOT_CLOCK_WAKE, club_calls_need_snap(&snap), state->wake_s);
}
