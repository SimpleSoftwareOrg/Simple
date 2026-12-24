#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"
#include "systems/desk/work/club_calls/tests/club_calls_bench.h"

enum { BYTES_HEX = 2 * SHA256_BYTES, BYTES_ROOM = sizeof(outcall_request_headers) + CLUB_REQ_TAIL_MAX };

typedef struct bytes_case {
    void (*prepare)(club_calls_state *state);
    uint16_t operation;
    char hash[BYTES_HEX + 1];
} bytes_case;

static club_calls_state bytes_state;
static _Alignas(8) unsigned char bytes_scratch[CLUB_REQ_ARENA_BYTES];
static unsigned char bytes_tail[CLUB_REQ_TAIL_MAX];
static unsigned char bytes_all[BYTES_ROOM];

static void bytes_named(club_calls_state *state) {
    state->config.path_bytes = 9u;
    memcpy(state->config.path, "/desk/mcp", 9u);
    state->config.secret_name_bytes = 10u;
    memcpy(state->config.secret_name, "OTHER_NAME", 10u);
}

static void bytes_defaults(club_calls_state *state) {
    state->config.budget_ms = 0u;
}

static void bytes_job(club_calls_state *state) {
    state->has_active_job = 1u;
    state->active_job.lease_seq = 99u;
    club_calls_bench_fill(state->active_job.job_id, WORK_CLUB_ID_BYTES, 0x10u);
}

static void bytes_report(club_calls_state *state) {
    static const char url[] = "https://site.test.example/p/7";
    state->has_report = 1u;
    club_calls_bench_fill(state->report.head.job_id, WORK_CLUB_ID_BYTES, 1u);
    club_calls_bench_fill(state->report.head.pub_id, WORK_CLUB_ID_BYTES, 2u);
    state->report.head.lease_seq = 42u;
    state->report.head.result = WORK_CLUB_RES_LIVE;
    state->report.head.submitted = 1u;
    state->report.head.evidence_count = 2u;
    club_calls_bench_fill(state->report.evidence[0], WORK_CLUB_HASH_BYTES, 0xABu);
    club_calls_bench_fill(state->report.evidence[1], WORK_CLUB_HASH_BYTES, 0x20u);
    state->report.head.url_bytes = sizeof url - 1u;
    memcpy(state->report.url, url, sizeof url - 1u);
}

static void bytes_failed(club_calls_state *state) {
    bytes_report(state);
    state->report.head.result = WORK_CLUB_RES_FAILED;
    state->has_fail_detail = 1u;
    state->fail_detail.fail_code = WORK_FAIL_TEXT_NOT_TYPEABLE;
    state->fail_detail.untypeable_count = 3u;
    state->fail_detail.lease_seq = state->report.head.lease_seq;
    memcpy(state->fail_detail.job_id, state->report.head.job_id, WORK_CLUB_ID_BYTES);
}

static const bytes_case bytes_cases[] = {
    {bytes_defaults, CLUB_OP_CLAIM, "b1e5a0bdf9cd9f062ddf8201f40a49538aa574b4a85bbceca0968b973672bbe4"},
    {bytes_named, CLUB_OP_CLAIM, "67a1740675bacc16694c88e0d08cfaf697e416acdb4837fe22217ee9fe5dcfef"},
    {bytes_job, CLUB_OP_RENEW, "da0c459cbaaddc122ebb3b5252f753ec4709092471fa4979ee3efea5202672ac"},
    {bytes_report, CLUB_OP_REPORT, "7a18cfed2ff3085ffd03edf95ae76a3445189d74b3bbfed52142ea4c08fd02bc"},
    {bytes_failed, CLUB_OP_REPORT, "168f3cc61e296dafed028979ee9c0838d0e699db315f9357ec97e3fe61871048"},
};

static uint32_t bytes_build(const bytes_case *row, club_calls_req_out *built) {
    const ev_head head = {.seq = 12u};
    const outcall_go event = {.service = CLUB_SERVICE, .operation = row->operation, .call = 7u, .budget_ms = 5000u, .starts = 3u,
                              .start_by_us = 1000, .deadline_us = 2000};
    const club_calls_req_in input = {.state = &bytes_state, .head = &head, .event = &event};
    memset(&bytes_state, 0, sizeof bytes_state);
    bytes_state.config.configured = 1u;
    bytes_state.config.host_bytes = 17u;
    memcpy(bytes_state.config.host, "club.test.example", 17u);
    row->prepare(&bytes_state);
    return club_calls_build_request(&input, bytes_scratch, sizeof bytes_scratch, built);
}

static bool bytes_hash(const club_calls_req_out *built, char hex[BYTES_HEX + 1]) {
    static const char digits[] = "0123456789abcdef";
    uint8_t digest[SHA256_BYTES];
    memcpy(bytes_all, &built->fixed, sizeof built->fixed);
    memcpy(bytes_all + sizeof built->fixed, built->tail, built->tail_bytes);
    if (!sha256_of(bytes_all, sizeof built->fixed + built->tail_bytes, digest)) return false;
    for (uint32_t index = 0u; index < SHA256_BYTES; index++) {
        hex[2u * index] = digits[digest[index] >> 4u];
        hex[2u * index + 1u] = digits[digest[index] & 15u];
    }
    hex[BYTES_HEX] = '\0';
    return true;
}

static void t_every_kind_of_call_keeps_its_bytes(ctest_t *test) {
    for (size_t index = 0u; index < sizeof bytes_cases / sizeof bytes_cases[0]; index++) {
        char hex[BYTES_HEX + 1];
        club_calls_req_out built = {.tail = bytes_tail, .tail_cap = sizeof bytes_tail};
        CHECK_EQ_U64(test, bytes_build(&bytes_cases[index], &built), OUTCALL_OUTCOME_OK);
        CHECK(test, bytes_hash(&built, hex));
        CHECK_EQ_MEM(test, hex, BYTES_HEX, bytes_cases[index].hash, BYTES_HEX);
    }
}

CTEST_SUITE("club_calls_request_bytes", {"every_kind_of_call_keeps_its_bytes", t_every_kind_of_call_keeps_its_bytes})
