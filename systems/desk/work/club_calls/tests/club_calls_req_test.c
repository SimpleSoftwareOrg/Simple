#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/cred/cred.h"
#include "systems/desk/work/club_calls/tests/club_calls_bench.h"

static club_calls_bench req_bench;
static club_calls_state req_state;
static unsigned char req_cfg_buf[512];
static _Alignas(8) unsigned char req_scratch[CLUB_REQ_ARENA_BYTES];
static _Alignas(8) unsigned char req_tail[CLUB_REQ_TAIL_MAX];

static bool club_calls_req_slice(const club_calls_req_out *built, uint32_t offset, uint32_t len, const char *lit) {
    size_t lit_len = strlen(lit);
    return len == lit_len && offset + len <= built->tail_bytes && memcmp(built->tail + offset, lit, len) == 0;
}

static bool club_calls_req_hdr_lens_ok(const outcall_request_headers *fixed) {
    uint8_t name_lens[4] = {fixed->header_name_bytes_1, fixed->header_name_bytes_2,
                            fixed->header_name_bytes_3, fixed->header_name_bytes_4};
    uint16_t value_lens[4] = {fixed->header_value_bytes_1, fixed->header_value_bytes_2,
                              fixed->header_value_bytes_3, fixed->header_value_bytes_4};
    static const uint8_t name_want[4] = {20u, 10u, 8u, 0u};
    static const uint16_t value_want[4] = {10u, 10u, 7u, 0u};
    for (size_t idx = 0u; idx < 4u; idx++) {
        if (name_lens[idx] != name_want[idx]) return false;
        if (value_lens[idx] != value_want[idx]) return false;
        if (fixed->header_secret[idx] != 0u) return false;
    }
    return fixed->header_count == 3u;
}

static bool club_calls_req_hdr_segs_ok(const club_calls_req_out *built, uint32_t offset) {
    static const char *const texts[6] = {"MCP-Protocol-Version", "Mcp-Method", "Mcp-Name",
                                         "2026-07-28", "tools/call", "posting"};
    static const uint8_t lens[6] = {20u, 10u, 8u, 10u, 10u, 7u};
    for (size_t idx = 0u; idx < 6u; idx++) {
        if (!club_calls_req_slice(built, offset, lens[idx], texts[idx])) return false;
        offset += lens[idx];
    }
    return offset == built->tail_bytes;
}

static bool club_calls_req_headers_ok(const club_calls_req_out *built, uint32_t body_off) {
    if (!club_calls_req_hdr_lens_ok(&built->fixed)) return false;
    return club_calls_req_hdr_segs_ok(built, body_off + built->fixed.body_bytes);
}

static bool club_calls_req_contains(const club_calls_req_out *built, uint32_t offset, uint32_t len, const char *lit) {
    size_t lit_len = strlen(lit);
    if (offset + len > built->tail_bytes || lit_len == 0u || len < lit_len) return false;
    for (uint32_t pos = 0u; pos + lit_len <= len; pos++) {
        if (memcmp(built->tail + offset + pos, lit, lit_len) == 0) return true;
    }
    return false;
}

static void club_calls_req_setup_state(club_calls_state *state) {
    memset(state, 0, sizeof *state);
    state->config.configured = 1u;
    state->config.host_bytes = 17u;
    memcpy(state->config.host, "club.test.example", 17u);
    state->config.path_bytes = 4u;
    memcpy(state->config.path, "/mcp", 4u);
    state->config.secret_name_bytes = 15u;
    memcpy(state->config.secret_name, "DESK_CLUB_TOKEN", 15u);
    state->config.budget_ms = 5000u;
    state->config.report_backoff_base_s = 5u;
    state->config.report_backoff_max_s = 300u;
    state->config.lease_renew_s = 60u;
}

static void club_calls_req_check_claim(ctest_t *test) {
    ev_head head = {.seq = 12u};
    outcall_go event = {.service = 1u, .operation = 1u, .call = 7u, .budget_ms = 5000u};
    club_calls_req_in input = {.state = &req_state, .head = &head, .event = &event};
    club_calls_req_out built = {.tail = req_tail, .tail_cap = sizeof req_tail};
    uint32_t body_off;
    club_calls_req_setup_state(&req_state);
    CHECK_EQ_U64(test, club_calls_build_request(&input, req_scratch, sizeof req_scratch, &built), 0);
    CHECK_EQ_U64(test, built.fixed.go_seq, 12);
    CHECK_EQ_U64(test, built.fixed.to_blob, 1);
    CHECK_EQ_U64(test, built.fixed.method_bytes, 4);
    CHECK_EQ_U64(test, built.fixed.type_bytes, 16);
    CHECK(test, club_calls_req_slice(&built, 0u, 4u, "POST"));
    CHECK(test, club_calls_req_slice(&built, 4u, 17u, "club.test.example"));
    CHECK(test, club_calls_req_contains(&built, 21u, built.fixed.path_bytes, "/mcp"));
    body_off = 4u + 17u + built.fixed.path_bytes + 16u + built.fixed.auth_bytes;
    CHECK(test, club_calls_req_contains(&built, body_off, built.fixed.body_bytes, "\"name\":\"posting\""));
    CHECK(test, club_calls_req_contains(&built, body_off, built.fixed.body_bytes, "\"action\":\"desk_claim\""));
    CHECK(test, club_calls_req_contains(&built, body_off, built.fixed.body_bytes, "2026-07-28"));
    CHECK(test, club_calls_req_headers_ok(&built, body_off));
}

static void club_calls_req_check_renew(ctest_t *test) {
    ev_head head = {.seq = 12u};
    outcall_go event = {.service = 1u, .operation = 3u, .call = 7u, .budget_ms = 5000u};
    club_calls_req_in input = {.state = &req_state, .head = &head, .event = &event};
    club_calls_req_out built = {.tail = req_tail, .tail_cap = sizeof req_tail};
    uint32_t body_off;
    club_calls_req_setup_state(&req_state);
    req_state.has_active_job = 1u;
    req_state.active_job.lease_seq = 99u;
    club_calls_bench_fill(req_state.active_job.job_id, 16u, 0x10u);
    CHECK_EQ_U64(test, club_calls_build_request(&input, req_scratch, sizeof req_scratch, &built), 0);
    CHECK_EQ_U64(test, built.fixed.to_blob, 0);
    body_off = 4u + 17u + built.fixed.path_bytes + 16u + built.fixed.auth_bytes;
    CHECK(test, club_calls_req_contains(&built, body_off, built.fixed.body_bytes, "\"action\":\"desk_renew\""));
    CHECK(test, club_calls_req_contains(&built, body_off, built.fixed.body_bytes, "\"lease_seq\":99"));
    CHECK(test, club_calls_req_headers_ok(&built, body_off));
}

static void t_club_calls_req_claim_and_renew_wire(ctest_t *test) {
    club_calls_req_check_claim(test);
    club_calls_req_check_renew(test);
}

static void t_club_calls_req_report_includes_lease_url_and_evidence(ctest_t *test) {
    ev_head head = {.seq = 21u};
    outcall_go event = {.service = 1u, .operation = 2u, .call = 9u, .budget_ms = 5000u};
    club_calls_req_in input = {.state = &req_state, .head = &head, .event = &event};
    club_calls_req_out built = {.tail = req_tail, .tail_cap = sizeof req_tail};
    static const char url[] = "https://site.test.example/p/7";
    uint32_t body_off;
    club_calls_req_setup_state(&req_state);
    req_state.has_report = 1u;
    club_calls_bench_fill(req_state.report.head.job_id, 16u, 1u);
    club_calls_bench_fill(req_state.report.head.pub_id, 16u, 2u);
    req_state.report.head.lease_seq = 42u;
    req_state.report.head.result = 1u;
    req_state.report.head.submitted = 1u;
    req_state.report.head.evidence_count = 1u;
    club_calls_bench_fill(req_state.report.evidence[0], 32u, 0xABu);
    req_state.report.head.url_bytes = (uint16_t)(sizeof url - 1u);
    memcpy(req_state.report.url, url, sizeof url - 1u);
    CHECK_EQ_U64(test, club_calls_build_request(&input, req_scratch, sizeof req_scratch, &built), 0);
    CHECK_EQ_U64(test, built.fixed.to_blob, 0);
    body_off = 4u + 17u + built.fixed.path_bytes + 16u + built.fixed.auth_bytes;
    CHECK(test, club_calls_req_contains(&built, body_off, built.fixed.body_bytes, "\"action\":\"desk_report\""));
    CHECK(test, club_calls_req_contains(&built, body_off, built.fixed.body_bytes, "\"result\":\"live\""));
    CHECK(test, club_calls_req_contains(&built, body_off, built.fixed.body_bytes, "\"lease_seq\":42"));
    CHECK(test, club_calls_req_contains(&built, body_off, built.fixed.body_bytes, url));
    CHECK(test, club_calls_req_contains(&built, body_off, built.fixed.body_bytes, "abacad"));
    CHECK(test, club_calls_req_headers_ok(&built, body_off));
}

static void t_club_calls_req_refuses_unconfigured_and_bad_ops(ctest_t *test) {
    ev_head head = {.seq = 1u};
    outcall_go event = {.service = 1u, .operation = 1u, .call = 1u};
    club_calls_req_in input = {.state = &req_state, .head = &head, .event = &event};
    club_calls_req_out built = {.tail = req_tail, .tail_cap = sizeof req_tail};
    memset(&req_state, 0, sizeof req_state);
    CHECK_EQ_U64(test, club_calls_build_request(&input, req_scratch, sizeof req_scratch, &built), 8);
    club_calls_req_setup_state(&req_state);
    event.service = 2u;
    CHECK_EQ_U64(test, club_calls_build_request(&input, req_scratch, sizeof req_scratch, &built), 1);
    event.service = 1u;
    event.operation = 2u;
    CHECK_EQ_U64(test, club_calls_build_request(&input, req_scratch, sizeof req_scratch, &built), 1);
    event.operation = 3u;
    CHECK_EQ_U64(test, club_calls_build_request(&input, req_scratch, sizeof req_scratch, &built), 1);
    event.operation = 9u;
    CHECK_EQ_U64(test, club_calls_build_request(&input, req_scratch, sizeof req_scratch, &built), 1);
}

static void t_club_calls_pack_config_checks_limits(ctest_t *test) {
    club_calls_config_text parts = {
        .host = core_str_from_cstr("club.test.example"),
        .path = core_str_from_cstr("/mcp"),
        .secret_name = core_str_from_cstr("DESK_TOKEN"),
    };
    work_club_config_set header = {.lease_renew_s = 7200u, .report_backoff_base_s = 5u, .report_backoff_max_s = 300u,
                                   .host_bytes = 17u, .path_bytes = 4u, .secret_name_bytes = 10u, .budget_ms = 15000u};
    CHECK_EQ_U64(test, club_calls_pack_config(&header, &parts, req_cfg_buf, sizeof req_cfg_buf), 55);
    header.lease_renew_s = 7201u;
    CHECK_EQ_U64(test, club_calls_pack_config(&header, &parts, req_cfg_buf, sizeof req_cfg_buf), 0);
    header.lease_renew_s = 60u;
    header.budget_ms = 15001u;
    CHECK_EQ_U64(test, club_calls_pack_config(&header, &parts, req_cfg_buf, sizeof req_cfg_buf), 0);
    CHECK(test, club_calls_bench_open(&req_bench));
    CHECK(test, !club_calls_is_configured(club_calls_bench_state(&req_bench)));
    CHECK(test, club_calls_bench_config(&req_bench, 60u, 5u, 300u));
    CHECK(test, club_calls_is_configured(club_calls_bench_state(&req_bench)));
    CHECK_EQ_U64(test, club_calls_backoff_delay(&club_calls_bench_state(&req_bench)->config, 0u), 5);
    CHECK_EQ_U64(test, club_calls_backoff_delay(&club_calls_bench_state(&req_bench)->config, 1u), 10);
    CHECK_EQ_U64(test, club_calls_backoff_delay(&club_calls_bench_state(&req_bench)->config, 10u), 300);
}

CTEST_SUITE("club_calls_req",
            {"club_calls_req_claim_and_renew_wire", t_club_calls_req_claim_and_renew_wire},
            {"club_calls_req_report_includes_lease_url_and_evidence",
             t_club_calls_req_report_includes_lease_url_and_evidence},
            {"club_calls_req_refuses_unconfigured_and_bad_ops", t_club_calls_req_refuses_unconfigured_and_bad_ops},
            {"club_calls_pack_config_checks_limits", t_club_calls_pack_config_checks_limits})
