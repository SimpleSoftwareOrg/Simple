#include "apps/desk/ctl_status/desk_ctl_status.h"

enum { DESK_CTL_ID_SIGNS = WORK_JOB_ID_BYTES * CORE_HEX_SIGNS_OF_BYTE };
_Static_assert(WORK_CLUB_ID_BYTES == WORK_JOB_ID_BYTES, "both ids fill the same room");

void desk_ctl_status_put_kv(core_buf_t *out, const char *key, const char *val) {
    core_buf_put_str(out, core_str_from_cstr(key));
    core_buf_put_char(out, '=');
    core_buf_put_str(out, core_str_from_cstr(val));
    core_buf_put_char(out, '\n');
}

void desk_ctl_status_put_u64(core_buf_t *out, const char *key, uint64_t val) {
    core_buf_put_str(out, core_str_from_cstr(key));
    core_buf_put_char(out, '=');
    core_buf_put_u64(out, val);
    core_buf_put_char(out, '\n');
}

void desk_st_put_i64(core_buf_t *out, const char *key, int64_t val) {
    core_buf_put_str(out, core_str_from_cstr(key));
    core_buf_put_char(out, '=');
    if (val < 0) {
        core_buf_put_char(out, '-');
        uint64_t mag = val == INT64_MIN ? (uint64_t)INT64_MAX + 1u : (uint64_t)(-val);
        core_buf_put_u64(out, mag);
    } else {
        core_buf_put_u64(out, (uint64_t)val);
    }
    core_buf_put_char(out, '\n');
}

const char *desk_st_lock_reason_name(uint8_t reason) {
    static const char *const names[] = {
        "none", "start", "held", "unknown", "probe_timeout",
        "rest", "no_landmark", "landmark_pending", "signin",
    };
    return reason < sizeof names / sizeof names[0] ? names[reason] : "unknown";
}

const char *desk_ctl_status_stop_reason_name(uint8_t reason) {
    static const char *const names[] = {
        "none", "landmark_failed", "unexpected_screen", "preview_differs", "cap_reached",
        "person_at_console", "verifier_unavailable", "submit_gate_closed", "monitor_down", "vm_gone",
        "verifier_refused", "control_missing", "key_stuck", "focus_moved", "word_not_shown",
    };
    return reason < sizeof names / sizeof names[0] ? names[reason] : "unknown";
}

static const char *desk_st_job_phase_name(const run_state *run) {
    static const char *const names[] = {
        "idle", "running", "at_gate", "waiting_person", "done", "stopped", "unknown", "waiting_readback",
    };
    uint8_t state = run_current_state(run);
    if (run == NULL || !run_is_active(run)) return state < sizeof names / sizeof names[0] ? names[state] : "none";
    if (run_waiting_readback(run)) return "waiting_readback";
    if (run_current_phase(run) == WORK_PHASE_ACT) return "act";
    if (run_current_phase(run) == WORK_PHASE_CAPTURE) return "capture";
    if (run_current_phase(run) == WORK_PHASE_CHECK) return "check";
    return state < sizeof names / sizeof names[0] ? names[state] : "running";
}

const char *desk_st_claim_outcome_name(uint8_t code) {
    static const char *const names[] = {"none", "job", "empty", "bad_job", "refused", "failed"};
    return code < sizeof names / sizeof names[0] ? names[code] : "none";
}

const char *desk_st_club_stop_name(uint8_t code) {
    static const char *const names[] = {
        "none", "other", "withdrawn", "cancelled", "moved", "event_gone", "event_over",
        "not_public", "not_approved", "changed", "channel_off", "closed", "not_known",
    };
    return code < sizeof names / sizeof names[0] ? names[code] : "other";
}

const char *desk_st_report_outcome_name(uint8_t code) {
    static const char *const names[] = {"none", "acked", "lease_lost", "job_unknown", "not_allowed"};
    return code < sizeof names / sizeof names[0] ? names[code] : "none";
}

void desk_st_put_job(core_buf_t *out, const club_calls_state *club, const run_state *run) {
    if (club != NULL && club->has_active_job != 0u) {
        char hex[DESK_CTL_ID_SIGNS + 1u];
        desk_ctl_hex_lower(club->active_job.job_id, WORK_CLUB_ID_BYTES, hex);
        hex[DESK_CTL_ID_SIGNS] = '\0';
        desk_ctl_status_put_kv(out, "job", hex);
    } else if (run != NULL && run_is_active(run)) {
        char hex[DESK_CTL_ID_SIGNS + 1u];
        desk_ctl_hex_lower(run->active_job_id, WORK_JOB_ID_BYTES, hex);
        hex[DESK_CTL_ID_SIGNS] = '\0';
        desk_ctl_status_put_kv(out, "job", hex);
    } else {
        desk_ctl_status_put_kv(out, "job", "none");
    }
    desk_ctl_status_put_u64(out, "job_step", run != NULL && run_is_active(run) ? run_current_step(run) : 0u);
    desk_ctl_status_put_kv(out, "job_phase", desk_st_job_phase_name(run));
}

static void desk_st_put_site_prefix(core_buf_t *out, core_str_t name, const char *field) {
    core_buf_put_str(out, core_str_from_cstr("site."));
    core_buf_put_str(out, name);
    core_buf_put_char(out, '.');
    core_buf_put_str(out, core_str_from_cstr(field));
    core_buf_put_char(out, '=');
}

void desk_st_put_site_u64(core_buf_t *out, core_str_t name, const char *field, uint64_t val) {
    desk_st_put_site_prefix(out, name, field);
    core_buf_put_u64(out, val);
    core_buf_put_char(out, '\n');
}

void desk_st_put_site_str(core_buf_t *out, core_str_t name, const char *field, const char *val) {
    desk_st_put_site_prefix(out, name, field);
    core_buf_put_str(out, core_str_from_cstr(val));
    core_buf_put_char(out, '\n');
}
