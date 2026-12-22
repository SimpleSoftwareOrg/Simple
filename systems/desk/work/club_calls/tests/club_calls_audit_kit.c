#include <string.h>

#include "systems/desk/work/club_calls/tests/club_calls_audit_kit.h"

static club_calls_state club_calls_audit_snapshot_state;

static const char club_calls_audit_job_body[] =
    "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":"
    "\"{\\\"status\\\":\\\"job\\\",\\\"job_id\\\":\\\"0102030405060708090a0b0c0d0e0f10\\\","
    "\\\"pub_id\\\":\\\"1112131415161718191a1b1c1d1e1f20\\\","
    "\\\"playbook_hash\\\":\\\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\\\","
    "\\\"content_hash\\\":\\\"bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb\\\","
    "\\\"lease_seq\\\":15,\\\"lease_end_utc\\\":1700001000,\\\"site_id\\\":1,\\\"flags\\\":0,"
    "\\\"text\\\":\\\"fake inline body text\\\",\\\"images\\\":[]}\"}]}}";

evtest_rc club_calls_audit_step_stored(club_calls_bench *bench, uint16_t kind,
                                       const void *payload, uint32_t len) {
    evtest_event event = {.kind = kind, .len = len, .payload = payload,
                          .time_us = bench->time_us, .stored = true};
    return evtest_kit_step(&bench->kit, &event);
}

evtest_rc club_calls_audit_step_checked(club_calls_bench *bench, uint16_t kind,
                                        const void *payload, uint32_t len) {
    evtest_event event = {.kind = kind, .len = len, .payload = payload,
                          .time_us = bench->time_us, .stored = false};
    return evtest_kit_step(&bench->kit, &event);
}

void club_calls_audit_save_state(const club_calls_bench *bench) {
    const club_calls_state *state = club_calls_bench_state(bench);
    if (state != NULL) club_calls_audit_snapshot_state = *state;
}

bool club_calls_audit_state_unchanged(const club_calls_bench *bench) {
    const club_calls_state *state = club_calls_bench_state(bench);
    if (state == NULL) return false;
    return memcmp(state, &club_calls_audit_snapshot_state, sizeof *state) == 0;
}

bool club_calls_audit_copy_output(const club_calls_bench *bench, uint16_t kind,
                                  void *out, uint32_t bytes) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (out == NULL) return false;
    if (!club_calls_bench_find_out(bench, kind, &head, &payload) || payload == NULL) return false;
    if (head.len < bytes) return false;
    memcpy(out, payload, bytes);
    return true;
}

bool club_calls_audit_start_go(club_calls_bench *bench, uint16_t operation, uint32_t call,
                               uint64_t *go_seq) {
    outcall_go go_ev = {.starts = 1u, .call = call, .service = 1u, .operation = operation,
                        .budget_ms = 5000u, .attempt = 1u};
    outcall_request_headers req;
    if (!club_calls_bench_step(bench, WORK_OUTCALL_GO, &go_ev, sizeof go_ev)) return false;
    if (!club_calls_audit_copy_output(bench, WORK_OUTCALL_REQUEST_HEADERS, &req, sizeof req)) return false;
    *go_seq = req.go_seq;
    return true;
}

bool club_calls_audit_finish_done(club_calls_bench *bench, uint16_t operation, uint32_t call,
                                  const outcall_result *res) {
    outcall_done done = {.call = call, .service = 1u, .operation = operation,
                         .retry_after_s = res->retry_after_s, .http_status = res->http_status,
                         .outcome = res->outcome, .attempts = 1u};
    memcpy(done.done_arg, res->done_arg, sizeof done.done_arg);
    return club_calls_bench_step(bench, WORK_OUTCALL_DONE, &done, sizeof done);
}

bool club_calls_audit_setup_claimed(club_calls_bench *bench, uint32_t renew_s) {
    outcall_result res;
    uint64_t go_seq = 0u;
    if (!club_calls_bench_open(bench)) return false;
    if (!club_calls_bench_config(bench, renew_s, 5u, 300u)) return false;
    if (!club_calls_bench_unlock(bench)) return false;
    if (!club_calls_bench_tick(bench, 0u)) return false;
    if (club_calls_bench_count_out(bench, WORK_OUTCALL_WANT) != 1u) return false;
    if (!club_calls_audit_start_go(bench, 1u, 1u, &go_seq)) return false;
    if (!club_calls_bench_answer_blob(bench, go_seq, 200u, club_calls_audit_job_body)) return false;
    if (!club_calls_audit_copy_output(bench, WORK_OUTCALL_RESULT, &res, sizeof res)) return false;
    return club_calls_audit_finish_done(bench, 1u, 1u, &res);
}
