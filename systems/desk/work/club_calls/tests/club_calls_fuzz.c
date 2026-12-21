#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/desk/work/club_calls/club_calls.h"

static _Alignas(8) unsigned char fuzz_scratch[CLUB_PARSE_WORK_BYTES];
static club_calls_parse_out fuzz_parsed;

static void club_calls_fuzz_check_bounds(const club_calls_job *job) {
    if (job->lease_seq == 0u || job->lease_seq > (uint64_t)INT64_MAX) abort();
    if (job->lease_end_utc <= 0 || job->site_id == 0u) abort();
    if (job->flags > 3u || job->text_bytes > 8192u || job->image_count > 4u) abort();
}

static void club_calls_fuzz_check_job(const club_calls_job *job, const uint8_t *done_arg) {
    club_calls_done_arg done;
    club_calls_fuzz_check_bounds(job);
    for (uint8_t idx = 0u; idx < job->image_count; idx++) {
        if (job->images[idx].byte_len == 0u || job->images[idx].byte_len > 16777216u) abort();
    }
    memcpy(&done, done_arg, sizeof done);
    if (done.verdict != CLUB_VERDICT_JOB) abort();
}

static void club_calls_fuzz_check_out(const club_calls_parse_out *parsed) {
    if (parsed->result.outcome > 10u || parsed->result.http_status > 599u) abort();
    if (parsed->result.retry_after_s > 3600u) abort();
    if (parsed->has_job != 0u) {
        if (parsed->result.outcome != 0u) abort();
        club_calls_fuzz_check_job(&parsed->job, parsed->result.done_arg);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    outcall_answered_headers event = {0};
    club_calls_parse_in input = {0};
    uint16_t operation;
    size_t body_len;
    if (size < 3u) return 0;
    operation = (uint16_t)(1u + (data[0] % 3u));
    event.go_seq = 1u;
    event.status = (uint16_t)(data[1] == 0u ? 200u : (uint16_t)(data[1] * 3u));
    if (event.status > 599u) event.status = 500u;
    event.outcome = (uint8_t)(data[2] % 12u);
    body_len = size - 3u;
    if (body_len > 65536u) body_len = 65536u;
    event.body_bytes = (uint32_t)body_len;
    event.exchanged = event.outcome == 0u ? 1u : 0u;
    input.event = &event;
    input.body = (core_str_t){(const char *)(data + 3u), body_len};
    input.scratch = fuzz_scratch;
    input.scratch_cap = sizeof fuzz_scratch;
    input.operation = operation;
    if (!club_calls_parse_answer(&input, &fuzz_parsed)) abort();
    club_calls_fuzz_check_out(&fuzz_parsed);
    return 0;
}
