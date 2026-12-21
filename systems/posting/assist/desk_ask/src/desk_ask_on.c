#include <string.h>

#include "systems/posting/assist/desk_ask/src/desk_ask_internal.h"

typedef struct desk_ask_work {
    core_arena_t arena;
    core_buf_t text;
    args_reader reader;
} desk_ask_work;

static bool desk_ask_ticket_valid(const call_request *event) {
    if (event->ticket.tool > CALL_TOOL_MAX || event->ticket.reserved != 0) return false;
    if (event->ticket.caller < CALL_CALLER_PERSON || event->ticket.caller > CALL_CALLER_LOGGED) return false;
    return event->args_bytes <= CALL_ARGS_MAX;
}

static bool desk_ask_address_own(const ev_view *view, const call_request *event) {
    uint32_t system = event->address.system;
    uint32_t expected_slot = ev_view_base(view) / EV_SCOPE_KINDS;
    if (system < 1u || system > CALL_SYSTEM_MAX || system != ev_view_system(view)) return false;
    return event->address.slot == expected_slot;
}

static bool desk_ask_load_facts(const ev_view *view, ev_out *out, desk_ask_run *run) {
    uint32_t room_bytes = 0;
    run->scratch = ev_scratch(out, &room_bytes);
    run->facts = (desk_ask_facts){
        .state = desk_ask_read_state(view),
        .jobs = desk_ask_read_jobs(view),
        .content = desk_ask_read_content(view),
    };
    if (run->scratch == NULL || room_bytes < sizeof *run->scratch) return false;
    return run->facts.state != NULL && run->facts.jobs != NULL && run->facts.content != NULL;
}

static bool desk_ask_authorize(const desk_ask_run *run) {
    if (run->call->ticket.caller != CALL_CALLER_READER) return false;
    if (run->call->ticket.person == 0) return false;
    return desk_ask_caller_allowed(run->facts.state, run->call->ticket.person);
}

static bool desk_ask_open_reader(desk_ask_work *work, const ev_view *view, desk_ask_run *run) {
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    if (tail == NULL || tail_bytes != run->call->args_bytes) return false;
    (void)core_arena_init(&work->arena, run->scratch->arena, sizeof run->scratch->arena);
    (void)core_buf_init(&work->text, run->scratch->text, sizeof run->scratch->text);
    run->reader = &work->reader;
    return args_open(&work->reader, &work->arena, (core_str_t){.ptr = (const char *)tail, .len = tail_bytes},
                     &work->text);
}

static void desk_ask_dispatch_action(const desk_ask_run *run) {
    if (run->action == ASSIST_DESK_TOOL_CLAIM) { desk_ask_do_claim(run); return; }
    if (run->action == ASSIST_DESK_TOOL_REPORT) { desk_ask_do_report(run); return; }
    if (run->action == ASSIST_DESK_TOOL_BLOB) { desk_ask_do_blob(run); return; }
    desk_ask_do_renew(run);
}

static bool desk_ask_check_gate(const desk_ask_run *run) {
    desk_ask_audit_spec audit = {.outcome = ASSIST_AUDIT_REFUSED, .reason = DESK_ASK_REASON_NOT_ALLOWED};
    if (run->call->ticket.tool >= ASSIST_DESK_TOOLS && run->call->ticket.tool != ASSIST_DESK_TOOL_BLOB) {
        audit.reason = DESK_ASK_REASON_UNKNOWN_TOOL;
        desk_ask_refuse(run, NULL, "not_allowed", &audit);
        return false;
    }
    if (!desk_ask_authorize(run)) {
        desk_ask_refuse(run, NULL, "not_allowed", &audit);
        return false;
    }
    if (run->now_utc <= 0) {
        audit.reason = DESK_ASK_REASON_UNAVAILABLE;
        desk_ask_refuse(run, NULL, "unavailable", &audit);
        return false;
    }
    return true;
}

static void desk_ask_dispatch_call(const ev_view *view, desk_ask_run *run, desk_ask_work *work) {
    desk_ask_audit_spec audit = {.outcome = ASSIST_AUDIT_INVALID, .reason = DESK_ASK_REASON_BAD_ARGS};
    if (!desk_ask_load_facts(view, run->out, run)) {
        desk_ask_reply_broken(run->call, run->out, run->action);
        return;
    }
    if (!desk_ask_check_gate(run)) return;
    if (!desk_ask_open_reader(work, view, run)) {
        desk_ask_refuse(run, NULL, "invalid_argument", &audit);
        return;
    }
    desk_ask_dispatch_action(run);
}

static bool desk_ask_is_other_tool(uint16_t tool) {
    if (tool >= ASSIST_SETUP_TOOL_FIRST && tool <= ASSIST_SETUP_TOOL_LAST) return true;
    return tool >= ASSIST_MANUAL_TOOL_FIRST && tool <= ASSIST_MANUAL_TOOL_LAST;
}

static uint8_t desk_ask_action_of(uint16_t tool) {
    uint8_t action = ASSIST_DESK_TOOL_UNKNOWN;
    if (tool < ASSIST_DESK_TOOLS) (void)desk_ask_narrow_u8(tool, &action);
    if (tool == ASSIST_DESK_TOOL_BLOB) action = ASSIST_DESK_TOOL_BLOB;
    return action;
}

void desk_ask_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out) {
    desk_ask_work work;
    desk_ask_run run;
    if (view == NULL || head == NULL || event == NULL || out == NULL) return;
    if (!desk_ask_ticket_valid(event) || !desk_ask_address_own(view, event)) return;
    if (desk_ask_is_other_tool(event->ticket.tool)) return;
    run = (desk_ask_run){.call = event, .out = out, .now_utc = desk_ask_now_utc(head),
                         .action = desk_ask_action_of(event->ticket.tool)};
    desk_ask_dispatch_call(view, &run, &work);
}

static bool desk_ask_lease_matches_job(const desk_jobs_state *jobs, const desk_ask_lease *lease,
                                       desk_job_summary *out_job) {
    uint32_t job_slot = desk_ask_find_open_job(jobs, lease->job_id);
    const desk_open_job *job;
    if (job_slot == DESK_ASK_NO_SLOT) return false;
    job = &jobs->open_jobs[job_slot];
    if (job->state != DESK_JOB_CLAIMED || job->lease_seq != lease->lease_seq ||
        job->worker_id != lease->worker_id) return false;
    memset(out_job, 0, sizeof *out_job);
    memcpy(out_job->job_id, job->job_id, ASSIST_ID_BYTES);
    memcpy(out_job->pub_id, job->pub_id, ASSIST_ID_BYTES);
    out_job->channel = job->channel;
    return true;
}

typedef struct desk_ask_expired_hit {
    desk_ask_lease lease;
    desk_job_summary job;
} desk_ask_expired_hit;

static bool desk_ask_find_expired(const desk_ask_state *state, const desk_jobs_state *jobs, int64_t now_utc,
                                  desk_ask_expired_hit *hit) {
    for (uint32_t idx = 0; idx < DESK_ASK_LEASES_CAP; idx++) {
        const desk_ask_lease *lease = &state->leases[idx];
        if (lease->used == 0 || now_utc < lease->lease_end_utc) continue;
        if (!desk_ask_lease_matches_job(jobs, lease, &hit->job)) continue;
        hit->lease = *lease;
        return true;
    }
    return false;
}

void desk_ask_on_clock_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    const desk_ask_state *state = desk_ask_read_state(view);
    const desk_jobs_state *jobs = desk_ask_read_jobs(view);
    int64_t now_utc = desk_ask_now_utc(head);
    desk_ask_expired_hit hit;
    const uint8_t *skip_job = NULL;
    clockwake_need need;
    if (state == NULL || jobs == NULL || event == NULL) return;
    if (now_utc > 0 && desk_ask_find_expired(state, jobs, now_utc, &hit)) {
        desk_ask_emit_expired_for(out, &hit.job, &hit.lease, now_utc);
        skip_job = hit.lease.job_id;
    }
    need = desk_ask_lease_need(state, now_utc, skip_job);
    (void)clockwake_after_tick(out, ASSIST_CLOCK_WAKE, need, event);
}
