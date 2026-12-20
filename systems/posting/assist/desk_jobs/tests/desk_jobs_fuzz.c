#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/posting/assist/desk_jobs/desk_jobs.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { FUZZ_MAX_STORED = 12, FUZZ_MAX_REQS = 8, FUZZ_PAYLOAD_MAX = 1024, FUZZ_STEP_BYTES = 20 };

static desk_jobs_state fuzz_state;
static unsigned char fuzz_payload[FUZZ_PAYLOAD_MAX];
static desk_jobs_outcome fuzz_outcome;
static desk_jobs_outcome fuzz_ticks[4];
static desk_job_summary fuzz_items[4];
static desk_report_req fuzz_report;
static desk_job_claim_view fuzz_claim;
static desk_evidence_view fuzz_evidence;

static void require(bool holds) {
    if (!holds) abort();
}

static uint16_t pick_kind(uint8_t selector) {
    static const uint16_t kinds[] = {
        ASSIST_JOB_OPENED,
        ASSIST_JOB_CLAIMED,
        ASSIST_LEASE_EXPIRED,
        ASSIST_JOB_REPORTED,
        ASSIST_REJECTED,
        ASSIST_PLAYBOOK_SET,
        0xFFFF,
    };
    return kinds[selector % (sizeof kinds / sizeof kinds[0])];
}

static void check_invariants(void) {
    uint32_t open = desk_jobs_open_count(&fuzz_state);
    require(open <= DESK_JOBS_OPEN_CAP);
    require(fuzz_state.evidence_count <= DESK_EVIDENCE_CAP);
    for (uint32_t slot = 0; slot < DESK_JOBS_OPEN_CAP; slot++) {
        uint8_t status = fuzz_state.open_jobs[slot].state;
        require(status == DESK_JOB_EMPTY || status == DESK_JOB_UNCLAIMED || status == DESK_JOB_CLAIMED);
        if (status == DESK_JOB_EMPTY) continue;
        require(fuzz_state.open_jobs[slot].channel >= 1 && fuzz_state.open_jobs[slot].channel <= 16);
        require(fuzz_state.open_jobs[slot].playbook_name_bytes >= 1 &&
                fuzz_state.open_jobs[slot].playbook_name_bytes <= 32);
    }
}

static void fold_arbitrary(const uint8_t *seed, size_t avail, uint64_t seq) {
    ev_head head;
    uint32_t length = avail < FUZZ_PAYLOAD_MAX ? (uint32_t)avail : FUZZ_PAYLOAD_MAX;
    memset(fuzz_payload, 0, sizeof fuzz_payload);
    if (length > 0) memcpy(fuzz_payload, seed, length);
    head.kind = pick_kind(seed[0]);
    head.len = (seed[1] & 1u) != 0 ? (((uint32_t)seed[2] << 8) | seed[3]) : length;
    head.reserved = 0;
    head.seq = seq;
    head.cause = 0;
    head.time_us = (int64_t)seed[4] * 1000;
    if (head.len <= FUZZ_PAYLOAD_MAX) (void)desk_jobs_fold(&fuzz_state, &head, fuzz_payload);
}

static void run_open_or_claim(const uint8_t *seed, uint8_t choice) {
    if (choice == 0) {
        desk_open_req req;
        memset(&req, 0, sizeof req);
        req.due.mode = seed[1] % 5u;
        req.due.channel = seed[2] % 20u;
        req.due.revision = seed[3];
        req.due.post_id[0] = seed[4];
        req.approval_hash[0] = seed[5];
        (void)desk_jobs_open(&fuzz_state, &req, &fuzz_outcome);
        return;
    }
    desk_claim_req req;
    memset(&req, 0, sizeof req);
    req.caller_id = seed[1];
    req.job_id[0] = seed[2];
    req.now_utc = (int64_t)seed[3] * 1000;
    (void)desk_jobs_claim(&fuzz_state, &req, &fuzz_claim, &fuzz_outcome);
}

static void run_report_or_select(const uint8_t *seed, uint8_t choice) {
    desk_summary_page page = {.items = fuzz_items, .cap = 4};
    desk_tick_out tick_out = {.items = fuzz_ticks, .cap = 4};
    uint8_t pub_id[ASSIST_ID_BYTES] = {0};
    if (choice == 2) {
        memset(&fuzz_report, 0, sizeof fuzz_report);
        fuzz_report.caller_id = seed[1];
        fuzz_report.job_id[0] = seed[2];
        fuzz_report.lease_seq = seed[3];
        fuzz_report.result = seed[4] % 6u;
        fuzz_report.stop_reason = seed[5] % 14u;
        fuzz_report.submitted = seed[6] & 3u;
        fuzz_report.evidence_count = seed[7] % 10u;
        (void)desk_jobs_report(&fuzz_state, &fuzz_report, &fuzz_outcome);
        return;
    }
    if (choice == 3) {
        (void)desk_jobs_tick(&fuzz_state, (int64_t)seed[1] * 1000, &tick_out);
        return;
    }
    pub_id[0] = seed[1];
    (void)desk_jobs_due(&fuzz_state, seed[2], &page);
    (void)desk_jobs_open_list(&fuzz_state, &page);
    (void)desk_jobs_for_channel(&fuzz_state, seed[3] % 20u, &page);
    (void)desk_jobs_evidence_of(&fuzz_state, pub_id, &fuzz_evidence);
}

static void deliver_request(const uint8_t *seed) {
    uint8_t choice = seed[0] % 5u;
    if (choice <= 1) run_open_or_claim(seed, choice);
    else run_report_or_select(seed, choice);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t stored = size == 0 ? 0 : data[0] % (FUZZ_MAX_STORED + 1u);
    size_t reqs = size < 2 ? 0 : data[1] % (FUZZ_MAX_REQS + 1u);
    size_t offset = 2;
    desk_jobs_init(&fuzz_state);
    if (size > 2 && (data[2] & 1u) != 0) (void)desk_jobs_set_identity(&fuzz_state, (uint32_t)data[2] + 1u);
    for (size_t idx = 0; idx < stored && offset + FUZZ_STEP_BYTES <= size; idx++) {
        fold_arbitrary(data + offset, size - offset, (uint64_t)idx + 1u);
        offset += FUZZ_STEP_BYTES;
    }
    check_invariants();
    for (size_t idx = 0; idx < reqs && offset + FUZZ_STEP_BYTES <= size; idx++) {
        deliver_request(data + offset);
        offset += FUZZ_STEP_BYTES;
    }
    check_invariants();
    return 0;
}
