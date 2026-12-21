#include "apps/desk/ctl/desk_ctl.h"

enum {
    DESK_STF_REFUSAL_WINDOW_S = 604800,
    DESK_STF_USEC_PER_SEC = 1000000
};

static const evidence_run *desk_stf_last_finished(const evidence_state *evi) {
    const evidence_run *best = NULL;
    for (uint32_t index = 0u; index < EVIDENCE_MAX_RUNS; index++) {
        const evidence_run *run = &evi->runs[index];
        if (run->used == 0u || run->active != 0u) continue;
        if (best == NULL || run->last_seq > best->last_seq ||
            (run->last_seq == best->last_seq && run->order_rank > best->order_rank)) {
            best = run;
        }
    }
    return best;
}

static void desk_stf_put_tokens(const evidence_state *evi, core_buf_t *out) {
    const evidence_run *run = evi != NULL ? desk_stf_last_finished(evi) : NULL;
    uint64_t tokens_in = 0u;
    uint64_t tokens_out = 0u;
    if (run == NULL || !evidence_run_tokens(evi, run->run_id, &tokens_in, &tokens_out)) {
        desk_ctl_status_put_kv(out, "last_run_tokens_in", "none");
        desk_ctl_status_put_kv(out, "last_run_tokens_out", "none");
        return;
    }
    desk_ctl_status_put_u64(out, "last_run_tokens_in", tokens_in);
    desk_ctl_status_put_u64(out, "last_run_tokens_out", tokens_out);
}

void desk_ctl_status_note_refusal(desk_ctl_status_obs *obs, int64_t time_us) {
    uint32_t slot;
    if (obs == NULL || time_us <= 0) return;
    slot = obs->refusal_head;
    if (slot >= DESK_CTL_REFUSAL_RING_CAP) slot = 0u;
    obs->refusal_times_us[slot] = time_us;
    slot++;
    if (slot >= DESK_CTL_REFUSAL_RING_CAP) slot = 0u;
    obs->refusal_head = slot;
    if (obs->refusal_count < DESK_CTL_REFUSAL_RING_CAP) obs->refusal_count++;
}

static bool desk_stf_within_window(int64_t now_us, int64_t then_us) {
    uint64_t elapsed;
    if (then_us <= 0 || now_us < then_us) return false;
    elapsed = (uint64_t)(now_us - then_us);
    return elapsed <= (uint64_t)DESK_STF_REFUSAL_WINDOW_S * (uint64_t)DESK_STF_USEC_PER_SEC;
}

bool desk_ctl_status_refusals_7d(const desk_ctl_status_obs *obs, int64_t now_utc_s,
                                 uint64_t *out_count) {
    int64_t now_us;
    uint64_t count = 0u;
    if (obs == NULL || out_count == NULL || now_utc_s <= 0) return false;
    if (now_utc_s > INT64_MAX / INT64_C(1000000)) return false;
    now_us = now_utc_s * INT64_C(1000000);
    for (uint32_t index = 0u;
         index < obs->refusal_count && index < DESK_CTL_REFUSAL_RING_CAP; index++) {
        if (desk_stf_within_window(now_us, obs->refusal_times_us[index])) count++;
    }
    *out_count = count;
    return true;
}

void desk_ctl_status_put_facts(const evidence_state *evi, const desk_ctl_state *ctl,
                               int64_t now_utc_s, core_buf_t *out) {
    uint64_t refusals = 0u;
    if (ctl == NULL || out == NULL) return;
    desk_stf_put_tokens(evi, out);
    if (!desk_ctl_status_refusals_7d(&ctl->obs, now_utc_s, &refusals)) {
        desk_ctl_status_put_kv(out, "verifier_refusals_7d", "none");
        return;
    }
    desk_ctl_status_put_u64(out, "verifier_refusals_7d", refusals);
}
