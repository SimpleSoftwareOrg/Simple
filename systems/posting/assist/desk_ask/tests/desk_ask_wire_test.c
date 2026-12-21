#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"
#include "systems/posting/assist/desk_ask/tests/desk_ask_bench.h"

static desk_ask_bench wire_bench;
static char wire_expected[DESK_ASK_JSON_BYTES];
static char wire_args[512];

static const char WIRE_CLUB_NONE_FIXTURE[] = "{\"status\":\"none\"}";
static const char WIRE_CLUB_OK_FIXTURE[] = "{\"status\":\"ok\"}";
static const char WIRE_CLUB_RENEW_FIXTURE[] = "{\"status\":\"ok\",\"lease_end_utc\":1700009000}";
static const char WIRE_CLUB_LOST_FIXTURE[] = "lease_lost";
static const char WIRE_CLUB_UNKNOWN_FIXTURE[] = "job_unknown";
static const char WIRE_CLUB_DENIED_FIXTURE[] = "not_allowed";

static void desk_ask_wire_setup(ctest_t *test) {
    CHECK(test, desk_ask_bench_open(&wire_bench));
    CHECK_EQ_I64(test, desk_ask_bench_set_caller(&wire_bench, DESK_ASK_BENCH_WORKER, 1u), EVTEST_OK);
    CHECK_EQ_I64(test, desk_ask_bench_set_site(&wire_bench, 7u, 3u, 1u), EVTEST_OK);
    CHECK_EQ_I64(test, desk_ask_bench_set_lease_minutes(&wire_bench, 15u), EVTEST_OK);
}

static evtest_rc desk_ask_wire_ask(uint16_t tool, uint8_t caller, int64_t now_utc, const char *args) {
    desk_ask_bench_call call = {.tool = tool, .caller = caller, .person = DESK_ASK_BENCH_WORKER,
                                .conn = 1u, .now_utc = now_utc, .args = args};
    return desk_ask_bench_ask(&wire_bench, &call);
}

static bool desk_ask_wire_seed(uint32_t num, const char *text, uint8_t job_id[ASSIST_ID_BYTES],
                               uint8_t pub_id[ASSIST_ID_BYTES]) {
    desk_ask_bench_job_spec spec = {.num = num, .channel = 7u, .approved = 1u, .due_utc = 1700000050,
                                    .text = text, .playbook_byte = 0xAAu};
    return desk_ask_bench_seed_job(&spec, job_id, pub_id);
}

static void t_desk_ask_wire_none_matches_club_fixture(ctest_t *test) {
    desk_ask_wire_setup(test);
    CHECK_EQ_I64(test, desk_ask_wire_ask(0u, 2u, 1700000100, "{}"), EVTEST_OK);
    CHECK_EQ_U64(test, wire_bench.reply_error, 0);
    CHECK_EQ_STR(test, wire_bench.reply_text, WIRE_CLUB_NONE_FIXTURE);
}

static void t_desk_ask_wire_job_matches_club_key_order_and_bytes(ctest_t *test) {
    uint8_t job_id[ASSIST_ID_BYTES], pub_id[ASSIST_ID_BYTES], text_hash[ASSIST_HASH_BYTES];
    char job_hex[33], pub_hex[33], pb_hex[65], ct_hex[65], tx_hex[65];
    const desk_open_job *open_job;
    static const char body_text[] = "Fixture approved event copy";
    static const char body_json[] = "{\"body_text\":\"Fixture approved event copy\"}";
    desk_ask_wire_setup(test);
    CHECK(test, desk_ask_wire_seed(9u, body_text, job_id, pub_id));
    CHECK_EQ_I64(test, desk_ask_wire_ask(0u, 2u, 1700000100, "{}"), EVTEST_OK);
    open_job = &desk_ask_bench_jobs()->open_jobs[0];
    CHECK(test, sha256_of(body_json, sizeof body_json - 1u, text_hash));
    desk_ask_bench_hex(job_id, 16, job_hex);
    desk_ask_bench_hex(pub_id, 16, pub_hex);
    desk_ask_bench_hex(open_job->playbook_hash, 32, pb_hex);
    desk_ask_bench_hex(open_job->approval_hash, 32, ct_hex);
    desk_ask_bench_hex(text_hash, 32, tx_hex);
    (void)snprintf(wire_expected, sizeof wire_expected,
                   "{\"status\":\"job\",\"job_id\":\"%s\",\"pub_id\":\"%s\",\"playbook_hash\":\"%s\","
                   "\"content_hash\":\"%s\",\"lease_seq\":1,\"lease_end_utc\":1700001000,\"site_id\":3,"
                   "\"flags\":1,\"text_hash\":\"%s\",\"text_bytes\":43,\"images\":[]}",
                   job_hex, pub_hex, pb_hex, ct_hex, tx_hex);
    CHECK_EQ_U64(test, wire_bench.reply_error, 0);
    CHECK_EQ_STR(test, wire_bench.reply_text, wire_expected);
    CHECK(test, strstr(wire_bench.reply_text, body_text) == NULL);
}

static void t_desk_ask_wire_refusals_match_club_fixtures(ctest_t *test) {
    uint8_t job_id[ASSIST_ID_BYTES], pub_id[ASSIST_ID_BYTES];
    char job_hex[33], pub_hex[33];
    desk_ask_wire_setup(test);
    CHECK_EQ_I64(test, desk_ask_wire_ask(0u, 1u, 1700000100, "{}"), EVTEST_OK);
    CHECK_EQ_STR(test, wire_bench.reply_text, WIRE_CLUB_DENIED_FIXTURE);
    CHECK(test, desk_ask_wire_seed(10u, "Wire post", job_id, pub_id));
    desk_ask_bench_hex(job_id, 16, job_hex);
    desk_ask_bench_hex(pub_id, 16, pub_hex);
    CHECK_EQ_I64(test, desk_ask_wire_ask(0u, 2u, 1700000100, "{}"), EVTEST_OK);
    (void)snprintf(wire_args, sizeof wire_args, "{\"job_id\":\"%s\",\"lease_seq\":1}", job_hex);
    CHECK_EQ_I64(test, desk_ask_wire_ask(2u, 2u, 1700008100, wire_args), EVTEST_OK);
    CHECK_EQ_STR(test, wire_bench.reply_text, WIRE_CLUB_LOST_FIXTURE);
    CHECK_EQ_I64(test, desk_ask_wire_ask(1u, 2u, 1700008100,
                                         "{\"job_id\":\"11111111111111111111111111111111\","
                                         "\"pub_id\":\"00000000000000000000000000000000\","
                                         "\"lease_seq\":1,\"result\":\"failed\","
                                         "\"stop_reason\":0,\"submitted\":false,"
                                         "\"evidence_hashes\":[]}"), EVTEST_OK);
    CHECK_EQ_STR(test, wire_bench.reply_text, WIRE_CLUB_UNKNOWN_FIXTURE);
    (void)snprintf(wire_args, sizeof wire_args,
                   "{\"job_id\":\"%s\",\"pub_id\":\"%s\",\"lease_seq\":1,\"result\":\"failed\","
                   "\"stop_reason\":0,\"submitted\":false,\"evidence_hashes\":[]}", job_hex, pub_hex);
    CHECK_EQ_I64(test, desk_ask_wire_ask(1u, 2u, 1700000200, wire_args), EVTEST_OK);
    CHECK_EQ_STR(test, wire_bench.reply_text, WIRE_CLUB_LOST_FIXTURE);
}

static void t_desk_ask_wire_ok_and_renew_match_club_fixtures(ctest_t *test) {
    uint8_t job_id[ASSIST_ID_BYTES], pub_id[ASSIST_ID_BYTES];
    char job_hex[33], pub_hex[33];
    desk_ask_wire_setup(test);
    CHECK(test, desk_ask_wire_seed(11u, "Wire ok", job_id, pub_id));
    desk_ask_bench_hex(job_id, 16, job_hex);
    desk_ask_bench_hex(pub_id, 16, pub_hex);
    CHECK_EQ_I64(test, desk_ask_wire_ask(0u, 2u, 1700007300, "{}"), EVTEST_OK);
    (void)snprintf(wire_args, sizeof wire_args, "{\"job_id\":\"%s\",\"lease_seq\":1}", job_hex);
    CHECK_EQ_I64(test, desk_ask_wire_ask(2u, 2u, 1700008100, wire_args), EVTEST_OK);
    CHECK_EQ_STR(test, wire_bench.reply_text, WIRE_CLUB_RENEW_FIXTURE);
    (void)snprintf(wire_args, sizeof wire_args,
                   "{\"job_id\":\"%s\",\"pub_id\":\"%s\",\"lease_seq\":1,\"result\":\"failed\","
                   "\"stop_reason\":0,\"submitted\":false,\"evidence_hashes\":[]}", job_hex, pub_hex);
    CHECK_EQ_I64(test, desk_ask_wire_ask(1u, 2u, 1700008200, wire_args), EVTEST_OK);
    CHECK_EQ_STR(test, wire_bench.reply_text, WIRE_CLUB_OK_FIXTURE);
}

CTEST_SUITE("desk_ask_wire",
            {"wire_none_matches_club_fixture", t_desk_ask_wire_none_matches_club_fixture},
            {"wire_job_matches_club_key_order_and_bytes", t_desk_ask_wire_job_matches_club_key_order_and_bytes},
            {"wire_refusals_match_club_fixtures", t_desk_ask_wire_refusals_match_club_fixtures},
            {"wire_ok_and_renew_match_club_fixtures", t_desk_ask_wire_ok_and_renew_match_club_fixtures})
