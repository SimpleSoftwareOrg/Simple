#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"
#include "systems/desk/work/club_calls/tests/club_calls_bench.h"

static _Alignas(8) unsigned char parse_scratch[CLUB_PARSE_WORK_BYTES];
static club_calls_parse_out parse_out;
static club_calls_done_arg parse_done;

typedef struct club_calls_parse_case {
    uint16_t operation;
    uint16_t status;
    uint8_t outcome;
    uint8_t reserved[3];
    const char *body;
} club_calls_parse_case;

static bool club_calls_run_parse(const club_calls_parse_case *spec, club_calls_parse_out *parsed) {
    outcall_answered_headers event = {.go_seq = 5u, .status = spec->status, .outcome = spec->outcome,
                              .body_bytes = (uint32_t)strlen(spec->body), .exchanged = spec->outcome == 0u ? 1u : 0u};
    club_calls_parse_in input = {.event = &event, .body = core_str_from_cstr(spec->body),
                                 .scratch = parse_scratch, .scratch_cap = sizeof parse_scratch,
                                 .operation = spec->operation};
    return club_calls_parse_answer(&input, parsed);
}

static bool club_calls_run_ok(uint16_t operation, uint16_t status, const char *body, club_calls_parse_out *parsed) {
    club_calls_parse_case spec = {.operation = operation, .status = status, .outcome = 0u, .body = body};
    return club_calls_run_parse(&spec, parsed);
}

static void t_club_calls_parse_no_job_and_ref_job(ctest_t *test) {
    static const char none_body[] =
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"{\\\"status\\\":\\\"none\\\"}\"}]}}";
    static const char job_body[] =
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":"
        "\"{\\\"status\\\":\\\"job\\\",\\\"job_id\\\":\\\"0102030405060708090a0b0c0d0e0f10\\\","
        "\\\"pub_id\\\":\\\"1112131415161718191a1b1c1d1e1f20\\\","
        "\\\"playbook_hash\\\":\\\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\\\","
        "\\\"content_hash\\\":\\\"bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb\\\","
        "\\\"lease_seq\\\":7,\\\"lease_end_utc\\\":1700001000,\\\"site_id\\\":3,\\\"flags\\\":1,"
        "\\\"text_hash\\\":\\\"cccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc\\\","
        "\\\"text_bytes\\\":120,\\\"images\\\":[{\\\"hash\\\":"
        "\\\"dddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddd\\\",\\\"bytes\\\":2048}]}\"}]}}";
    CHECK(test, club_calls_run_ok(1u, 200u, none_body, &parse_out));
    CHECK_EQ_U64(test, parse_out.result.outcome, 0);
    CHECK_EQ_U64(test, parse_out.has_job, 0);
    memcpy(&parse_done, parse_out.result.done_arg, sizeof parse_done);
    CHECK_EQ_U64(test, parse_done.verdict, 1);
    CHECK(test, club_calls_run_ok(1u, 200u, job_body, &parse_out));
    CHECK_EQ_U64(test, parse_out.result.outcome, 0);
    CHECK_EQ_U64(test, parse_out.has_job, 1);
    CHECK_EQ_U64(test, parse_out.job.lease_seq, 7);
    CHECK_EQ_U64(test, parse_out.job.site_id, 3);
    CHECK_EQ_U64(test, parse_out.job.flags, 1);
    CHECK_EQ_U64(test, parse_out.job.text_bytes, 120);
    CHECK_EQ_U64(test, parse_out.job.has_text_blob, 1);
    CHECK_EQ_MEM(test, parse_out.job.text_blob_hash, 32u, parse_out.job.text_hash, 32u);
    CHECK_EQ_U64(test, parse_out.job.image_count, 1);
    CHECK_EQ_U64(test, parse_out.job.images[0].byte_len, 2048);
}

static void t_club_calls_parse_inline_text_hashes_without_storing(ctest_t *test) {
    uint8_t want_hash[32];
    static const char body[] =
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"text\":"
        "\"{\\\"status\\\":\\\"job\\\",\\\"job_id\\\":\\\"0102030405060708090a0b0c0d0e0f10\\\","
        "\\\"pub_id\\\":\\\"1112131415161718191a1b1c1d1e1f20\\\","
        "\\\"playbook_hash\\\":\\\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\\\","
        "\\\"content_hash\\\":\\\"bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb\\\","
        "\\\"lease_seq\\\":8,\\\"lease_end_utc\\\":1700001000,\\\"site_id\\\":2,\\\"flags\\\":0,"
        "\\\"text\\\":\\\"fake venue event copy\\\",\\\"images\\\":[]}\",\"type\":\"text\"}]}}";
    CHECK(test, sha256_of("fake venue event copy", 21u, want_hash));
    CHECK(test, club_calls_run_ok(1u, 200u, body, &parse_out));
    CHECK_EQ_U64(test, parse_out.has_job, 1);
    CHECK_EQ_U64(test, parse_out.job.text_bytes, 21);
    CHECK_EQ_U64(test, parse_out.job.has_text_blob, 0);
    CHECK_EQ_MEM(test, parse_out.job.text_hash, 32u, want_hash, 32u);
}

static void t_club_calls_parse_bad_unknown_field(ctest_t *test) {
    static const char bad_unknown[] =
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":"
        "\"{\\\"status\\\":\\\"job\\\",\\\"job_id\\\":\\\"0102030405060708090a0b0c0d0e0f10\\\","
        "\\\"pub_id\\\":\\\"1112131415161718191a1b1c1d1e1f20\\\","
        "\\\"playbook_hash\\\":\\\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\\\","
        "\\\"content_hash\\\":\\\"bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb\\\","
        "\\\"lease_seq\\\":11,\\\"lease_end_utc\\\":1700001000,\\\"site_id\\\":3,\\\"flags\\\":0,"
        "\\\"text_hash\\\":\\\"cccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc\\\","
        "\\\"text_bytes\\\":12,\\\"images\\\":[],\\\"extra\\\":1}\"}]}}";
    CHECK(test, club_calls_run_ok(1u, 200u, bad_unknown, &parse_out));
    CHECK_EQ_U64(test, parse_out.has_job, 0);
    CHECK_EQ_U64(test, parse_out.result.outcome, 4);
    memcpy(&parse_done, parse_out.result.done_arg, sizeof parse_done);
    CHECK_EQ_U64(test, parse_done.verdict, 3);
    CHECK_EQ_U64(test, parse_done.has_bad_ids, 1);
    CHECK_EQ_U64(test, parse_done.lease_seq, 11);
    CHECK_EQ_U64(test, parse_done.bad_detail, 4);
}

static void t_club_calls_parse_bad_mixed_text(ctest_t *test) {
    static const char bad_mixed[] =
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":"
        "\"{\\\"status\\\":\\\"job\\\",\\\"job_id\\\":\\\"0102030405060708090a0b0c0d0e0f10\\\","
        "\\\"pub_id\\\":\\\"1112131415161718191a1b1c1d1e1f20\\\","
        "\\\"playbook_hash\\\":\\\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\\\","
        "\\\"content_hash\\\":\\\"bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb\\\","
        "\\\"lease_seq\\\":12,\\\"lease_end_utc\\\":1700001000,\\\"site_id\\\":3,\\\"flags\\\":0,"
        "\\\"text\\\":\\\"hi\\\",\\\"text_hash\\\":\\\"cccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc\\\","
        "\\\"text_bytes\\\":2,\\\"images\\\":[]}\"}]}}";
    CHECK(test, club_calls_run_ok(1u, 200u, bad_mixed, &parse_out));
    CHECK_EQ_U64(test, parse_out.has_job, 0);
    memcpy(&parse_done, parse_out.result.done_arg, sizeof parse_done);
    CHECK_EQ_U64(test, parse_done.verdict, 3);
    CHECK_EQ_U64(test, parse_done.has_bad_ids, 1);
    CHECK_EQ_U64(test, parse_done.lease_seq, 12);
}

static void t_club_calls_parse_bad_ids_and_duplicates_drop_bad_ids(ctest_t *test) {
    static const char dup_job[] =
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":"
        "\"{\\\"status\\\":\\\"job\\\",\\\"job_id\\\":\\\"0102030405060708090a0b0c0d0e0f10\\\","
        "\\\"job_id\\\":\\\"2102030405060708090a0b0c0d0e0f10\\\",\\\"lease_seq\\\":5}\"}]}}";
    static const char zero_pub[] =
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":"
        "\"{\\\"status\\\":\\\"job\\\",\\\"job_id\\\":\\\"0102030405060708090a0b0c0d0e0f10\\\","
        "\\\"pub_id\\\":\\\"00000000000000000000000000000000\\\",\\\"lease_seq\\\":5}\"}]}}";
    static const char bad_site[] =
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":"
        "\"{\\\"status\\\":\\\"job\\\",\\\"job_id\\\":\\\"0102030405060708090a0b0c0d0e0f10\\\","
        "\\\"lease_seq\\\":0,\\\"site_id\\\":70000}\"}]}}";
    CHECK(test, club_calls_run_ok(1u, 200u, dup_job, &parse_out));
    memcpy(&parse_done, parse_out.result.done_arg, sizeof parse_done);
    CHECK_EQ_U64(test, parse_done.verdict, 3);
    CHECK_EQ_U64(test, parse_done.has_bad_ids, 0);
    CHECK_EQ_U64(test, parse_done.bad_detail, 5);
    CHECK(test, club_calls_run_ok(1u, 200u, zero_pub, &parse_out));
    memcpy(&parse_done, parse_out.result.done_arg, sizeof parse_done);
    CHECK_EQ_U64(test, parse_done.verdict, 3);
    CHECK_EQ_U64(test, parse_done.has_bad_ids, 1);
    CHECK(test, club_calls_run_ok(1u, 200u, bad_site, &parse_out));
    memcpy(&parse_done, parse_out.result.done_arg, sizeof parse_done);
    CHECK_EQ_U64(test, parse_done.verdict, 3);
    CHECK_EQ_U64(test, parse_done.has_bad_ids, 0);
}

static void t_club_calls_parse_report_and_renew(ctest_t *test) {
    static const char ok_body[] =
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"{\\\"status\\\":\\\"ok\\\"}\"}]}}";
    static const char lost_body[] =
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"lease_lost\"}],\"isError\":true}}";
    static const char renew_body[] =
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":"
        "\"{\\\"status\\\":\\\"ok\\\",\\\"lease_end_utc\\\":1700009000}\"}]}}";
    static const char rpc_err[] =
        "{\"jsonrpc\":\"2.0\",\"error\":{\"code\":-32000,\"message\":\"not_allowed\"}}";
    CHECK(test, club_calls_run_ok(2u, 200u, ok_body, &parse_out));
    memcpy(&parse_done, parse_out.result.done_arg, sizeof parse_done);
    CHECK_EQ_U64(test, parse_done.verdict, 4);
    CHECK(test, club_calls_run_ok(2u, 200u, lost_body, &parse_out));
    CHECK_EQ_U64(test, parse_out.result.outcome, 1);
    memcpy(&parse_done, parse_out.result.done_arg, sizeof parse_done);
    CHECK_EQ_U64(test, parse_done.verdict, 5);
    CHECK(test, club_calls_run_ok(3u, 200u, renew_body, &parse_out));
    memcpy(&parse_done, parse_out.result.done_arg, sizeof parse_done);
    CHECK_EQ_U64(test, parse_done.verdict, 8);
    CHECK_EQ_I64(test, parse_done.lease_end_utc, 1700009000);
    CHECK(test, club_calls_run_ok(2u, 200u, rpc_err, &parse_out));
    memcpy(&parse_done, parse_out.result.done_arg, sizeof parse_done);
    CHECK_EQ_U64(test, parse_done.verdict, 7);
}

static void t_club_calls_parse_http_and_driver_errors(ctest_t *test) {
    club_calls_parse_case timeout_case = {.operation = 1u, .status = 0u, .outcome = 3u, .body = ""};
    CHECK(test, club_calls_run_ok(1u, 401u, "", &parse_out));
    CHECK_EQ_U64(test, parse_out.result.outcome, 6);
    CHECK(test, club_calls_run_ok(1u, 429u, "", &parse_out));
    CHECK_EQ_U64(test, parse_out.result.outcome, 7);
    CHECK(test, club_calls_run_ok(1u, 413u, "", &parse_out));
    CHECK_EQ_U64(test, parse_out.result.outcome, 5);
    CHECK(test, club_calls_run_ok(1u, 503u, "", &parse_out));
    CHECK_EQ_U64(test, parse_out.result.outcome, 9);
    CHECK(test, club_calls_run_parse(&timeout_case, &parse_out));
    CHECK_EQ_U64(test, parse_out.result.outcome, 3);
}

CTEST_SUITE("club_calls_parse",
            {"club_calls_parse_no_job_and_ref_job", t_club_calls_parse_no_job_and_ref_job},
            {"club_calls_parse_inline_text_hashes_without_storing",
             t_club_calls_parse_inline_text_hashes_without_storing},
            {"club_calls_parse_bad_unknown_field", t_club_calls_parse_bad_unknown_field},
            {"club_calls_parse_bad_mixed_text", t_club_calls_parse_bad_mixed_text},
            {"club_calls_parse_bad_ids_and_duplicates_drop_bad_ids",
             t_club_calls_parse_bad_ids_and_duplicates_drop_bad_ids},
            {"club_calls_parse_report_and_renew", t_club_calls_parse_report_and_renew},
            {"club_calls_parse_http_and_driver_errors", t_club_calls_parse_http_and_driver_errors})
