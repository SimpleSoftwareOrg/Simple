#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/cred/cred.h"
#include "systems/desk/work/club_calls/tests/club_calls_bench.h"

static club_calls_bench secret_bench;
static const char secret_value[] = "fake-desk-secret-9876543210";
static char secret_filled_buf[256];
static cred_filled secret_filled;

static core_str_t club_calls_secret_lookup(const void *ctx, core_str_t name, bool taken) {
    (void)ctx;
    (void)taken;
    if (name.len == 15u && memcmp(name.ptr, "DESK_CLUB_TOKEN", 15u) == 0) {
        return core_str_from_cstr(secret_value);
    }
    return (core_str_t){NULL, 0u};
}

static bool club_calls_secret_seg(const unsigned char *payload, uint32_t len, uint32_t *offset,
                                  const char *lit) {
    size_t lit_len = strlen(lit);
    if (*offset > len || lit_len > len - *offset || memcmp(payload + *offset, lit, lit_len) != 0) return false;
    *offset += (uint32_t)lit_len;
    return true;
}

static bool club_calls_secret_headers_ok(const unsigned char *payload, uint32_t len,
                                         const outcall_request_headers *req) {
    uint32_t offset = (uint32_t)sizeof *req + req->method_bytes + req->host_bytes + req->path_bytes +
                      req->type_bytes + req->auth_bytes + req->capture_bytes + req->body_bytes;
    if (req->header_count != 3u) return false;
    for (size_t index = 0u; index < 4u; index++) if (req->header_secret[index] != 0u) return false;
    return club_calls_secret_seg(payload, len, &offset, "MCP-Protocol-Version") &&
           club_calls_secret_seg(payload, len, &offset, "Mcp-Method") &&
           club_calls_secret_seg(payload, len, &offset, "Mcp-Name") &&
           club_calls_secret_seg(payload, len, &offset, "2026-07-28") &&
           club_calls_secret_seg(payload, len, &offset, "tools/call") &&
           club_calls_secret_seg(payload, len, &offset, "posting");
}

static bool club_calls_check_auth_tmpl(const unsigned char *payload, uint32_t len) {
    outcall_request_headers req;
    core_buf_t out;
    size_t auth_off;
    cred_source source = {.lookup = club_calls_secret_lookup};
    if (len < sizeof req) return false;
    memcpy(&req, payload, sizeof req);
    auth_off = sizeof req + req.method_bytes + req.host_bytes + req.path_bytes + req.type_bytes;
    if (auth_off + req.auth_bytes > len || !club_calls_secret_headers_ok(payload, len, &req)) return false;
    if (!core_buf_init(&out, secret_filled_buf, sizeof secret_filled_buf)) return false;
    secret_filled = (cred_filled){.out = &out, .most = sizeof secret_filled_buf};
    if (cred_fill((core_str_t){(const char *)(payload + auth_off), req.auth_bytes}, &source, &secret_filled) != CRED_OK) {
        return false;
    }
    return core_buf_len(&out) == 7u + sizeof secret_value - 1u &&
           memcmp(secret_filled_buf, "Bearer ", 7u) == 0 &&
           memcmp(secret_filled_buf + 7u, secret_value, sizeof secret_value - 1u) == 0;
}

static void club_calls_check_op_has_no_secret(ctest_t *test, uint16_t operation, uint32_t call) {
    outcall_go go_ev = {.starts = 1u, .call = call, .service = 1u, .operation = operation, .budget_ms = 5000u,
                        .attempt = 1u};
    const unsigned char *ptr = NULL;
    ev_head head;
    CHECK(test, club_calls_bench_step(&secret_bench, WORK_OUTCALL_GO, &go_ev, sizeof go_ev));
    CHECK(test, club_calls_bench_find_out(&secret_bench, WORK_OUTCALL_REQUEST_HEADERS, &head, &ptr));
    CHECK(test, club_calls_check_auth_tmpl(ptr, head.len));
    CHECK(test, !club_calls_bench_outputs_have(&secret_bench, secret_value));
    CHECK(test, !club_calls_bench_journal_has(&secret_bench, secret_value));
}

static void t_club_calls_secret_never_enters_entries_for_all_three_calls(ctest_t *test) {
    work_club_report_queued rep = {.lease_seq = 55u, .result = 4u, .stop_reason = 3u};
    work_club_job_claimed job = {.lease_seq = 55u, .lease_end_utc = 1700001000, .site_id = 1u};
    work_run_wanted wanted = {.site_id = 1u};
    CHECK(test, club_calls_bench_open(&secret_bench));
    CHECK(test, club_calls_bench_config(&secret_bench, 60u, 5u, 300u));
    club_calls_bench_fill(job.job_id, 16u, 1u);
    club_calls_bench_fill(job.pub_id, 16u, 2u);
    memcpy(wanted.job_id, job.job_id, 16u);
    memcpy(wanted.pub_id, job.pub_id, 16u);
    memcpy(rep.job_id, job.job_id, 16u);
    memcpy(rep.pub_id, job.pub_id, 16u);
    CHECK(test, club_calls_bench_step(&secret_bench, WORK_CLUB_JOB_CLAIMED, &job, sizeof job));
    CHECK(test, club_calls_bench_step(&secret_bench, WORK_RUN_WANTED, &wanted, sizeof wanted));
    club_calls_check_op_has_no_secret(test, 1u, 1u);
    club_calls_check_op_has_no_secret(test, 3u, 2u);
    CHECK(test, club_calls_bench_step(&secret_bench, WORK_CLUB_REPORT_QUEUED, &rep, sizeof rep));
    club_calls_check_op_has_no_secret(test, 2u, 3u);
    CHECK(test, !club_calls_bench_journal_has(&secret_bench, secret_value));
}

static void t_club_calls_headers_are_literals_never_secrets(ctest_t *test) {
    outcall_go go_ev = {.starts = 1u, .call = 1u, .service = 1u, .operation = 1u, .budget_ms = 5000u, .attempt = 1u};
    const unsigned char *ptr = NULL;
    ev_head head;
    CHECK(test, club_calls_bench_open(&secret_bench));
    CHECK(test, club_calls_bench_config(&secret_bench, 60u, 5u, 300u));
    CHECK(test, club_calls_bench_step(&secret_bench, WORK_OUTCALL_GO, &go_ev, sizeof go_ev));
    CHECK(test, club_calls_bench_find_out(&secret_bench, WORK_OUTCALL_REQUEST_HEADERS, &head, &ptr));
    CHECK(test, ptr != NULL && head.len >= OUTCALL_REQUEST_HEADERS_BYTES);
    if (ptr != NULL) CHECK(test, club_calls_check_auth_tmpl(ptr, head.len));
    CHECK(test, !club_calls_bench_outputs_have(&secret_bench, secret_value));
}

CTEST_SUITE("club_calls_secret",
            {"club_calls_secret_never_enters_entries_for_all_three_calls",
             t_club_calls_secret_never_enters_entries_for_all_three_calls},
            {"club_calls_headers_are_literals_never_secrets",
             t_club_calls_headers_are_literals_never_secrets})
