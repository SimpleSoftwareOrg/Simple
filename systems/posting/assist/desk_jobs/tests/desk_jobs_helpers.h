#ifndef SYSTEMS_POSTING_ASSIST_DESK_JOBS_TESTS_DESK_JOBS_HELPERS_H
#define SYSTEMS_POSTING_ASSIST_DESK_JOBS_TESTS_DESK_JOBS_HELPERS_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/posting/assist/desk_jobs/desk_jobs.h"

enum { HELPER_DESK_ID = 7001, HELPER_OTHER_ID = 7002, HELPER_CHANNEL = 7 };

typedef struct helper_job_spec {
    uint32_t number;
    uint8_t channel;
    uint8_t reserved[3];
    int64_t due_utc;
} helper_job_spec;

void helper_fill_id(uint8_t out[ASSIST_ID_BYTES], uint8_t tag, uint32_t number);
void helper_fill_hash(uint8_t out[ASSIST_HASH_BYTES], uint8_t tag);
__attribute__((warn_unused_result)) bool helper_fold_outcome(desk_jobs_state *state, const desk_jobs_outcome *outcome, uint64_t seq);
__attribute__((warn_unused_result)) bool helper_set_playbook(desk_jobs_state *state, uint8_t channel, const char *name, uint8_t hash_tag);
__attribute__((warn_unused_result)) desk_open_req helper_make_open(uint32_t number, uint8_t channel, int64_t due_utc);
__attribute__((warn_unused_result)) bool helper_open_job(desk_jobs_state *state, helper_job_spec spec, uint8_t job_id[ASSIST_ID_BYTES]);
__attribute__((warn_unused_result)) bool helper_claim_job(desk_jobs_state *state, const uint8_t job_id[ASSIST_ID_BYTES], int64_t now_utc,
                                                          desk_job_claim_view *claim);

#endif
