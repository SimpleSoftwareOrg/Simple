#include <string.h>

#include "rt/require.h"
#include "systems/posting/assist/desk_jobs/tests/desk_jobs_helpers.h"

static desk_jobs_outcome helper_outcome;

static uint8_t helper_low_byte(uint32_t value) {
    uint32_t masked = value & 0xFFu;
    uint8_t byte;
    memcpy(&byte, &masked, sizeof byte);
    return byte;
}

static uint8_t helper_u8_of_len(size_t value) {
    uint8_t narrowed = 0;
    if (value <= UINT8_MAX) memcpy(&narrowed, &value, sizeof narrowed);
    return narrowed;
}

void helper_fill_id(uint8_t out[ASSIST_ID_BYTES], uint8_t tag, uint32_t number) {
    memset(out, tag, ASSIST_ID_BYTES);
    out[0] = helper_low_byte(number);
    out[1] = helper_low_byte(number >> 8);
    out[2] = helper_low_byte(number >> 16);
    out[3] = helper_low_byte(number >> 24);
}

void helper_fill_hash(uint8_t out[ASSIST_HASH_BYTES], uint8_t tag) {
    memset(out, tag, ASSIST_HASH_BYTES);
}

bool helper_fold_outcome(desk_jobs_state *state, const desk_jobs_outcome *outcome, uint64_t seq) {
    ev_head head;
    for (uint8_t index = 0; index < outcome->emit_count; index++) {
        uint16_t kind = outcome->emits[index].kind;
        if (kind < ASSIST_JOB_OPENED || kind > ASSIST_PLAYBOOK_SET) continue;
        memset(&head, 0, sizeof head);
        head.kind = kind;
        head.len = outcome->emits[index].len;
        head.seq = seq + index;
        if (!desk_jobs_fold(state, &head, outcome->emits[index].payload)) return false;
    }
    return true;
}

bool helper_set_playbook(desk_jobs_state *state, uint8_t channel, const char *name, uint8_t hash_tag) {
    desk_playbook_req req;
    memset(&req, 0, sizeof req);
    req.playbook_name = name;
    req.name_bytes = helper_u8_of_len(strlen(name));
    req.channel = channel;
    helper_fill_hash(req.playbook_hash, hash_tag);
    if (!desk_jobs_set_playbook(state, &req, &helper_outcome)) return false;
    return helper_fold_outcome(state, &helper_outcome, 1);
}

desk_open_req helper_make_open(uint32_t number, uint8_t channel, int64_t due_utc) {
    desk_open_req req;
    memset(&req, 0, sizeof req);
    helper_fill_id(req.due.post_id, 0x22, number);
    req.due.due_utc = due_utc;
    req.due.revision = 1;
    req.due.attempt = 0;
    req.due.channel = channel;
    req.due.mode = EDITORIAL_MODE_DESK;
    rigor_require(desk_jobs_pub_key(req.due.post_id, req.due.revision, channel, req.due.pub_id));
    helper_fill_hash(req.approval_hash, helper_low_byte(0x40u + (number & 0x1Fu)));
    return req;
}

bool helper_open_job(desk_jobs_state *state, helper_job_spec spec, uint8_t job_id[ASSIST_ID_BYTES]) {
    desk_open_req req = helper_make_open(spec.number, spec.channel, spec.due_utc);
    if (!desk_jobs_open(state, &req, &helper_outcome) || helper_outcome.status != DESK_OUTCOME_ACCEPTED) return false;
    if (!desk_jobs_job_key(req.due.pub_id, job_id)) return false;
    return helper_fold_outcome(state, &helper_outcome, 10);
}

bool helper_claim_job(desk_jobs_state *state, const uint8_t job_id[ASSIST_ID_BYTES], int64_t now_utc,
                      desk_job_claim_view *claim) {
    desk_claim_req req;
    memset(&req, 0, sizeof req);
    req.caller_id = HELPER_DESK_ID;
    req.now_utc = now_utc;
    memcpy(req.job_id, job_id, ASSIST_ID_BYTES);
    if (!desk_jobs_claim(state, &req, claim, &helper_outcome)) return false;
    return helper_fold_outcome(state, &helper_outcome, 20);
}
