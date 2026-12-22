#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/work/club_calls/tests/club_calls_audit_kit.h"

static club_calls_state club_calls_audit_request_state;
static club_calls_state club_calls_audit_request_saved;
static _Alignas(8) unsigned char club_calls_audit_request_scratch[CLUB_REQ_ARENA_BYTES];
static _Alignas(8) unsigned char club_calls_audit_request_tail[CLUB_REQ_TAIL_MAX];
static char club_calls_audit_request_path[CLUB_REQ_PATH_MAX];
static char club_calls_audit_request_secret[CLUB_REQ_AUTH_MAX];

static void club_calls_audit_request_defaults(void) {
    memset(&club_calls_audit_request_state, 0, sizeof club_calls_audit_request_state);
    club_calls_audit_request_state.config.configured = 1u;
    club_calls_audit_request_state.config.host_bytes = 17u;
    memcpy(club_calls_audit_request_state.config.host, "club.test.example", 17u);
    club_calls_audit_request_state.config.path_bytes = 4u;
    memcpy(club_calls_audit_request_state.config.path, "/mcp", 4u);
    club_calls_audit_request_state.config.secret_name_bytes = 15u;
    memcpy(club_calls_audit_request_state.config.secret_name, "DESK_CLUB_TOKEN", 15u);
    club_calls_audit_request_state.config.budget_ms = 5000u;
    club_calls_audit_request_state.config.report_backoff_base_s = 5u;
    club_calls_audit_request_state.config.report_backoff_max_s = 300u;
    club_calls_audit_request_state.config.lease_renew_s = 60u;
}

static void club_calls_audit_request_save(void) {
    club_calls_audit_request_saved = club_calls_audit_request_state;
}

static bool club_calls_audit_request_same(void) {
    return memcmp(&club_calls_audit_request_state, &club_calls_audit_request_saved,
                  sizeof club_calls_audit_request_state) == 0;
}

static void club_calls_audit_request_input(club_calls_req_in *input, outcall_go *event, ev_head *head) {
    *head = (ev_head){.seq = 12u};
    *event = (outcall_go){.service = 1u, .operation = 1u, .call = 7u, .budget_ms = 5000u};
    *input = (club_calls_req_in){.state = &club_calls_audit_request_state, .head = head, .event = event};
}

static void club_calls_audit_request_built(club_calls_req_out *built) {
    *built = (club_calls_req_out){.tail = club_calls_audit_request_tail, .tail_cap = sizeof club_calls_audit_request_tail};
}

static uint32_t club_calls_audit_request_build(const club_calls_req_in *input, club_calls_req_out *built) {
    return club_calls_build_request(input, club_calls_audit_request_scratch,
                                    sizeof club_calls_audit_request_scratch, built);
}

static void t_club_calls_audit_request_refuses_null_arguments_and_short_scratch(ctest_t *test) {
    club_calls_req_in input;
    club_calls_req_out built;
    outcall_go event;
    ev_head head;
    club_calls_audit_request_defaults();
    club_calls_audit_request_save();
    club_calls_audit_request_input(&input, &event, &head);
    club_calls_audit_request_built(&built);
    CHECK_EQ_U64(test, club_calls_audit_request_build(&input, NULL), 1u);
    CHECK_EQ_U64(test, club_calls_build_request(NULL, club_calls_audit_request_scratch,
                                                sizeof club_calls_audit_request_scratch, &built), 1u);
    input.state = NULL;
    CHECK_EQ_U64(test, club_calls_audit_request_build(&input, &built), 1u);
    input.state = &club_calls_audit_request_state;
    input.head = NULL;
    CHECK_EQ_U64(test, club_calls_audit_request_build(&input, &built), 1u);
    input.head = &head;
    input.event = NULL;
    CHECK_EQ_U64(test, club_calls_audit_request_build(&input, &built), 1u);
    input.event = &event;
    CHECK_EQ_U64(test, club_calls_build_request(&input, NULL,
                                                sizeof club_calls_audit_request_scratch, &built), 1u);
    CHECK_EQ_U64(test, club_calls_build_request(&input, club_calls_audit_request_scratch,
                                                sizeof club_calls_audit_request_scratch - 1u, &built), 1u);
    CHECK_EQ_U64(test, built.tail_bytes, 0u);
    CHECK(test, club_calls_audit_request_same());
    CHECK_EQ_U64(test, club_calls_audit_request_build(&input, &built), 0u);
}

static void t_club_calls_audit_request_refuses_unconfigured_and_bad_operations(ctest_t *test) {
    club_calls_req_in input;
    club_calls_req_out built;
    outcall_go event;
    ev_head head;
    club_calls_audit_request_defaults();
    club_calls_audit_request_input(&input, &event, &head);
    club_calls_audit_request_built(&built);
    club_calls_audit_request_state.config.configured = 0u;
    club_calls_audit_request_save();
    CHECK_EQ_U64(test, club_calls_audit_request_build(&input, &built), 8u);
    CHECK(test, club_calls_audit_request_same());
    club_calls_audit_request_defaults();
    club_calls_audit_request_save();
    event.service = 2u;
    CHECK_EQ_U64(test, club_calls_audit_request_build(&input, &built), 1u);
    event.service = 1u;
    event.operation = 0u;
    CHECK_EQ_U64(test, club_calls_audit_request_build(&input, &built), 1u);
    event.operation = 4u;
    CHECK_EQ_U64(test, club_calls_audit_request_build(&input, &built), 1u);
    event.operation = 2u;
    CHECK_EQ_U64(test, club_calls_audit_request_build(&input, &built), 1u);
    event.operation = 3u;
    CHECK_EQ_U64(test, club_calls_audit_request_build(&input, &built), 1u);
    CHECK(test, club_calls_audit_request_same());
}

static void t_club_calls_audit_request_renew_refuses_zero_lease_and_short_tail(ctest_t *test) {
    club_calls_req_in input;
    club_calls_req_out built;
    outcall_go event;
    ev_head head;
    club_calls_audit_request_defaults();
    club_calls_audit_request_input(&input, &event, &head);
    club_calls_audit_request_built(&built);
    event.operation = 3u;
    club_calls_audit_request_state.has_active_job = 1u;
    club_calls_audit_request_state.active_job.lease_seq = 0u;
    club_calls_audit_request_save();
    CHECK_EQ_U64(test, club_calls_audit_request_build(&input, &built), 1u);
    club_calls_audit_request_state.active_job.lease_seq = 99u;
    built.tail_cap = 10u;
    CHECK_EQ_U64(test, club_calls_audit_request_build(&input, &built), 1u);
    built.tail = NULL;
    built.tail_cap = sizeof club_calls_audit_request_tail;
    CHECK_EQ_U64(test, club_calls_audit_request_build(&input, &built), 1u);
    club_calls_audit_request_built(&built);
    CHECK_EQ_U64(test, club_calls_audit_request_build(&input, &built), 0u);
}

static void t_club_calls_audit_request_path_accepts_64_refuses_65_and_bad_path(ctest_t *test) {
    club_calls_req_in input;
    club_calls_req_out built;
    outcall_go event;
    ev_head head;
    club_calls_audit_request_defaults();
    club_calls_audit_request_input(&input, &event, &head);
    club_calls_audit_request_built(&built);
    memset(club_calls_audit_request_path, 'a', sizeof club_calls_audit_request_path);
    club_calls_audit_request_path[0] = '/';
    club_calls_audit_request_state.config.path_bytes = 64u;
    memcpy(club_calls_audit_request_state.config.path, club_calls_audit_request_path, 64u);
    CHECK_EQ_U64(test, club_calls_audit_request_build(&input, &built), 0u);
    club_calls_audit_request_state.config.path_bytes = 65u;
    memcpy(club_calls_audit_request_state.config.path, club_calls_audit_request_path, 64u);
    club_calls_audit_request_state.config.path[64] = 'a';
    CHECK_EQ_U64(test, club_calls_audit_request_build(&input, &built), 8u);
    club_calls_audit_request_state.config.path_bytes = 4u;
    memcpy(club_calls_audit_request_state.config.path, "mcp", 3u);
    CHECK_EQ_U64(test, club_calls_audit_request_build(&input, &built), 8u);
    memcpy(club_calls_audit_request_state.config.path, "/a\\b", 4u);
    CHECK_EQ_U64(test, club_calls_audit_request_build(&input, &built), 8u);
    club_calls_audit_request_state.config.path_bytes = 0u;
    CHECK_EQ_U64(test, club_calls_audit_request_build(&input, &built), 0u);
}

static void t_club_calls_audit_request_secret_accepts_64_refuses_65_and_bad_name(ctest_t *test) {
    club_calls_req_in input;
    club_calls_req_out built;
    outcall_go event;
    ev_head head;
    club_calls_audit_request_defaults();
    club_calls_audit_request_input(&input, &event, &head);
    club_calls_audit_request_built(&built);
    memset(club_calls_audit_request_secret, 'a', sizeof club_calls_audit_request_secret);
    club_calls_audit_request_state.config.secret_name_bytes = 64u;
    memcpy(club_calls_audit_request_state.config.secret_name, club_calls_audit_request_secret, 64u);
    CHECK_EQ_U64(test, club_calls_audit_request_build(&input, &built), 0u);
    club_calls_audit_request_state.config.secret_name_bytes = 65u;
    memcpy(club_calls_audit_request_state.config.secret_name, club_calls_audit_request_secret, 64u);
    club_calls_audit_request_state.config.secret_name[64] = 'a';
    CHECK_EQ_U64(test, club_calls_audit_request_build(&input, &built), 8u);
    club_calls_audit_request_state.config.secret_name_bytes = 5u;
    memcpy(club_calls_audit_request_state.config.secret_name, "bad !", 5u);
    CHECK_EQ_U64(test, club_calls_audit_request_build(&input, &built), 8u);
    club_calls_audit_request_state.config.secret_name_bytes = 0u;
    CHECK_EQ_U64(test, club_calls_audit_request_build(&input, &built), 0u);
}

static void t_club_calls_audit_request_report_refuses_missing_report_and_bad_url(ctest_t *test) {
    club_calls_req_in input;
    club_calls_req_out built;
    outcall_go event;
    ev_head head;
    club_calls_audit_request_defaults();
    club_calls_audit_request_input(&input, &event, &head);
    club_calls_audit_request_built(&built);
    event.operation = 2u;
    CHECK_EQ_U64(test, club_calls_audit_request_build(&input, &built), 1u);
    club_calls_audit_request_state.has_report = 1u;
    club_calls_audit_request_state.report.head.lease_seq = 55u;
    club_calls_audit_request_state.report.head.result = 1u;
    club_calls_audit_request_state.report.head.evidence_count = 0u;
    club_calls_audit_request_state.report.head.url_bytes = 513u;
    CHECK_EQ_U64(test, club_calls_audit_request_build(&input, &built), 0u);
    CHECK(test, built.fixed.body_bytes > 0u);
    club_calls_audit_request_state.report.head.url_bytes = 0u;
    club_calls_audit_request_state.report.head.evidence_count = 9u;
    CHECK_EQ_U64(test, club_calls_audit_request_build(&input, &built), 0u);
    CHECK(test, built.fixed.body_bytes > 0u);
}

static void t_club_calls_audit_request_host_253_accepts_254_refuses(ctest_t *test) {
    club_calls_req_in input;
    club_calls_req_out built;
    outcall_go event;
    ev_head head;
    club_calls_audit_request_defaults();
    club_calls_audit_request_input(&input, &event, &head);
    club_calls_audit_request_built(&built);
    club_calls_audit_request_state.config.host_bytes = 253u;
    memset(club_calls_audit_request_state.config.host, 'a', 253u);
    CHECK_EQ_U64(test, club_calls_audit_request_build(&input, &built), 0u);
    CHECK_EQ_U64(test, built.fixed.host_bytes, 253u);
    club_calls_audit_request_state.config.host_bytes = 254u;
    memset(club_calls_audit_request_state.config.host, 'a', 254u);
    CHECK_EQ_U64(test, club_calls_audit_request_build(&input, &built), 8u);
    club_calls_audit_request_state.config.host_bytes = 0u;
    CHECK_EQ_U64(test, club_calls_audit_request_build(&input, &built), 8u);
}

CTEST_SUITE("club_calls_audit_request",
            {"club_calls_audit_request_refuses_null_and_short_scratch",
             t_club_calls_audit_request_refuses_null_arguments_and_short_scratch},
            {"club_calls_audit_request_refuses_unconfigured_and_bad_operations",
             t_club_calls_audit_request_refuses_unconfigured_and_bad_operations},
            {"club_calls_audit_request_renew_refuses_zero_lease_and_short_tail",
             t_club_calls_audit_request_renew_refuses_zero_lease_and_short_tail},
            {"club_calls_audit_request_path_accepts_64_refuses_65_and_bad_path",
             t_club_calls_audit_request_path_accepts_64_refuses_65_and_bad_path},
            {"club_calls_audit_request_secret_bounds_and_bad_name",
             t_club_calls_audit_request_secret_accepts_64_refuses_65_and_bad_name},
            {"club_calls_audit_request_report_refuses_missing_and_bad_url",
             t_club_calls_audit_request_report_refuses_missing_report_and_bad_url},
            {"club_calls_audit_request_host_253_accepts_254_refuses",
             t_club_calls_audit_request_host_253_accepts_254_refuses})
