#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"
#include "systems/posting/assist/desk_ask/tests/desk_ask_bench.h"

static desk_ask_bench act_bench;
static char act_args[1536];
static unsigned char act_tail[ASSIST_REPORT_TAIL_MAX];
static char act_first_reply[DESK_ASK_JSON_BYTES];
static desk_ask_state act_folded;

static void desk_ask_setup_act(ctest_t *test) {
    CHECK(test, desk_ask_bench_open(&act_bench));
    CHECK_EQ_I64(test, desk_ask_bench_set_caller(&act_bench, DESK_ASK_BENCH_WORKER, 1u), EVTEST_OK);
}

static evtest_rc desk_ask_act_claim(uint64_t conn, int64_t now_utc, const char *args) {
    desk_ask_bench_call call = {.tool = 0u, .caller = 4u, .person = DESK_ASK_BENCH_WORKER,
                                .conn = conn, .now_utc = now_utc, .args = args};
    return desk_ask_bench_ask(&act_bench, &call);
}

static evtest_rc desk_ask_act_report(uint64_t conn, int64_t now_utc, const char *args) {
    desk_ask_bench_call call = {.tool = 1u, .caller = 4u, .person = DESK_ASK_BENCH_WORKER,
                                .conn = conn, .now_utc = now_utc, .args = args};
    return desk_ask_bench_ask(&act_bench, &call);
}

static evtest_rc desk_ask_act_renew(uint64_t conn, int64_t now_utc, const char *args) {
    desk_ask_bench_call call = {.tool = 2u, .caller = 4u, .person = DESK_ASK_BENCH_WORKER,
                                .conn = conn, .now_utc = now_utc, .args = args};
    return desk_ask_bench_ask(&act_bench, &call);
}

typedef struct desk_ask_pair {
    uint8_t job_id[ASSIST_ID_BYTES];
    uint8_t pub_id[ASSIST_ID_BYTES];
} desk_ask_pair;

typedef struct desk_ask_pair_hex {
    const char *job_hex;
    const char *pub_hex;
} desk_ask_pair_hex;

static bool desk_ask_seed_plain(uint32_t num, int64_t due_utc, const char *text, desk_ask_pair *out_ids) {
    desk_ask_bench_job_spec spec = {.num = num, .channel = 7u, .approved = 1u, .due_utc = due_utc,
                                    .text = text, .playbook_byte = 0xAAu};
    return desk_ask_bench_seed_job(&spec, out_ids->job_id, out_ids->pub_id);
}

static void desk_ask_build_report(char *out, size_t cap, const desk_ask_pair_hex *ids, const char *extra) {
    (void)snprintf(out, cap, "{\"job_id\":\"%s\",\"pub_id\":\"%s\",%s}", ids->job_hex, ids->pub_hex, extra);
}

static void t_desk_ask_claim_none_and_reoffer_same_job(ctest_t *test) {
    desk_ask_pair first_pair;
    desk_ask_pair second_pair;
    assist_job_claimed claimed;
    desk_ask_setup_act(test);
    CHECK_EQ_I64(test, desk_ask_act_claim(1u, 0, "{}"), EVTEST_OK);
    CHECK_EQ_U64(test, act_bench.reply_error, 0);
    CHECK_EQ_STR(test, act_bench.reply_text, "{\"status\":\"none\"}");
    CHECK(test, desk_ask_seed_plain(1u, 1800000100, "First post", &first_pair));
    CHECK(test, desk_ask_seed_plain(2u, 1800000200, "Second post", &second_pair));
    CHECK_EQ_I64(test, desk_ask_act_claim(2u, 0, "{}"), EVTEST_OK);
    CHECK_EQ_U64(test, desk_ask_bench_count(&act_bench, ASSIST_JOB_CLAIMED), 1);
    CHECK(test, desk_ask_bench_claimed(&act_bench, &claimed));
    CHECK_EQ_MEM(test, claimed.job_id, 16, first_pair.job_id, 16);
    CHECK_EQ_I64(test, claimed.lease_end_utc, DESK_ASK_BENCH_START_UTC + 900);
    strcpy(act_first_reply, act_bench.reply_text);
    CHECK_EQ_I64(test, desk_ask_act_claim(3u, 0, "{}"), EVTEST_OK);
    CHECK_EQ_U64(test, desk_ask_bench_count(&act_bench, ASSIST_JOB_CLAIMED), 0);
    CHECK_EQ_STR(test, act_bench.reply_text, act_first_reply);
}

static void t_desk_ask_claim_refuses_images_and_unapproved(ctest_t *test) {
    uint8_t job_id[ASSIST_ID_BYTES], pub_id[ASSIST_ID_BYTES];
    desk_ask_bench_job_spec img = {.num = 3u, .channel = 7u, .image_count = 1u, .approved = 1u,
                                   .due_utc = 1800000100, .text = "With image", .playbook_byte = 0xAAu};
    desk_ask_bench_job_spec draft = {.num = 4u, .channel = 7u, .approved = 0u, .due_utc = 1800000100,
                                     .text = "Draft", .playbook_byte = 0xAAu};
    desk_ask_setup_act(test);
    CHECK(test, desk_ask_bench_seed_job(&img, job_id, pub_id));
    CHECK_EQ_I64(test, desk_ask_act_claim(1u, 0, "{}"), EVTEST_OK);
    CHECK_EQ_U64(test, act_bench.reply_error, 1);
    CHECK_EQ_STR(test, act_bench.reply_text,
                 "bad_content: image hash and byte size are not recorded in calendar.event_images_set");
    CHECK_EQ_U64(test, desk_ask_bench_count(&act_bench, ASSIST_JOB_CLAIMED), 0);
    desk_ask_bench_reset_facts(&act_bench);
    CHECK_EQ_I64(test, desk_ask_bench_set_caller(&act_bench, DESK_ASK_BENCH_WORKER, 1u), EVTEST_OK);
    CHECK(test, desk_ask_bench_seed_job(&draft, job_id, pub_id));
    CHECK_EQ_I64(test, desk_ask_act_claim(2u, 0, "{}"), EVTEST_OK);
    CHECK_EQ_STR(test, act_bench.reply_text, "bad_content");
}

static void t_desk_ask_report_live_and_repeat_idempotent(ctest_t *test) {
    desk_ask_pair pair;
    uint8_t hash[32];
    char job_hex[33], pub_hex[33], hash_hex[65];
    assist_job_reported reported;
    uint32_t tail_len = 0;
    desk_ask_setup_act(test);
    CHECK(test, desk_ask_seed_plain(5u, 1800000100, "Live post", &pair));
    desk_ask_bench_hex(pair.job_id, 16, job_hex);
    desk_ask_bench_hex(pair.pub_id, 16, pub_hex);
    desk_ask_bench_fill(hash, 32, 0xABu);
    desk_ask_bench_hex(hash, 32, hash_hex);
    CHECK_EQ_I64(test, desk_ask_act_claim(1u, 0, "{}"), EVTEST_OK);
    (void)snprintf(act_args, sizeof act_args,
                   "{\"job_id\":\"%s\",\"pub_id\":\"%s\",\"lease_seq\":1,\"result\":\"live\","
                   "\"stop_reason\":0,\"submitted\":true,\"url\":\"https://site.test.example/p/5\","
                   "\"evidence_hashes\":[\"%s\"]}", job_hex, pub_hex, hash_hex);
    CHECK_EQ_I64(test, desk_ask_act_report(2u, DESK_ASK_BENCH_START_UTC + 10, act_args), EVTEST_OK);
    CHECK_EQ_STR(test, act_bench.reply_text, "{\"status\":\"ok\"}");
    CHECK(test, desk_ask_bench_reported(&act_bench, &reported, act_tail, &tail_len));
    CHECK_EQ_U64(test, reported.result, 1);
    CHECK_EQ_U64(test, reported.evidence_count, 1);
    CHECK_EQ_U64(test, tail_len, 61);
    CHECK_EQ_I64(test, desk_ask_act_report(3u, DESK_ASK_BENCH_START_UTC + 5000, act_args), EVTEST_OK);
    CHECK_EQ_STR(test, act_bench.reply_text, "{\"status\":\"ok\"}");
    CHECK_EQ_U64(test, desk_ask_bench_count(&act_bench, ASSIST_JOB_REPORTED), 0);
}

static void t_desk_ask_report_refusals_and_zero_pub_id(ctest_t *test) {
    desk_ask_pair pair;
    char job_hex[33], pub_hex[33], zero_hex[33];
    desk_ask_pair_hex ids = {.job_hex = job_hex, .pub_hex = pub_hex};
    desk_ask_pair_hex missing_ids = {.job_hex = "99999999999999999999999999999999", .pub_hex = pub_hex};
    desk_ask_pair_hex zero_pub_ids = {.job_hex = job_hex, .pub_hex = zero_hex};
    desk_ask_setup_act(test);
    CHECK(test, desk_ask_seed_plain(6u, 1800000100, "Report checks", &pair));
    desk_ask_bench_hex(pair.job_id, 16, job_hex);
    desk_ask_bench_hex(pair.pub_id, 16, pub_hex);
    memset(zero_hex, '0', 32);
    zero_hex[32] = '\0';
    desk_ask_build_report(act_args, sizeof act_args, &ids,
                          "\"lease_seq\":1,\"result\":\"failed\",\"stop_reason\":0,\"submitted\":false,"
                          "\"evidence_hashes\":[]");
    CHECK_EQ_I64(test, desk_ask_act_report(1u, 0, act_args), EVTEST_OK);
    CHECK_EQ_STR(test, act_bench.reply_text, "lease_lost");
    CHECK_EQ_I64(test, desk_ask_act_claim(2u, 0, "{}"), EVTEST_OK);
    desk_ask_build_report(act_args, sizeof act_args, &missing_ids,
                          "\"lease_seq\":1,\"result\":\"failed\",\"stop_reason\":0,\"submitted\":false,"
                          "\"evidence_hashes\":[]");
    CHECK_EQ_I64(test, desk_ask_act_report(3u, 0, act_args), EVTEST_OK);
    CHECK_EQ_STR(test, act_bench.reply_text, "job_unknown");
    desk_ask_build_report(act_args, sizeof act_args, &zero_pub_ids,
                          "\"lease_seq\":1,\"result\":\"failed\",\"reason\":\"bad job\",\"stop_reason\":0,"
                          "\"submitted\":false,\"evidence_hashes\":[]");
    CHECK_EQ_I64(test, desk_ask_act_report(4u, 0, act_args), EVTEST_OK);
    CHECK_EQ_STR(test, act_bench.reply_text, "{\"status\":\"ok\"}");
}

static void t_desk_ask_renew_extends_and_delays_expiry(ctest_t *test) {
    desk_ask_pair pair;
    char job_hex[33];
    assist_lease_renewed renewed;
    desk_ask_setup_act(test);
    CHECK_EQ_I64(test, desk_ask_bench_set_lease_minutes(&act_bench, 10u), EVTEST_OK);
    CHECK_EQ_U64(test, desk_ask_lease_minutes(desk_ask_bench_state()), 10);
    CHECK(test, desk_ask_seed_plain(7u, 1800000100, "Renew post", &pair));
    desk_ask_bench_hex(pair.job_id, 16, job_hex);
    CHECK_EQ_I64(test, desk_ask_act_claim(1u, 0, "{}"), EVTEST_OK);
    (void)snprintf(act_args, sizeof act_args, "{\"job_id\":\"%s\",\"lease_seq\":1}", job_hex);
    CHECK_EQ_I64(test, desk_ask_act_renew(2u, DESK_ASK_BENCH_START_UTC + 300, act_args), EVTEST_OK);
    CHECK_EQ_STR(test, act_bench.reply_text, "{\"status\":\"ok\",\"lease_end_utc\":1800000900}");
    CHECK(test, desk_ask_bench_renewed(&act_bench, &renewed));
    CHECK_EQ_I64(test, renewed.lease_end_utc, 1800000900);
    CHECK_EQ_I64(test, desk_ask_bench_tick(&act_bench, DESK_ASK_BENCH_START_UTC + 600), EVTEST_OK);
    CHECK_EQ_U64(test, desk_ask_bench_count(&act_bench, ASSIST_LEASE_EXPIRED), 0);
    CHECK_EQ_I64(test, desk_ask_bench_tick(&act_bench, DESK_ASK_BENCH_START_UTC + 900), EVTEST_OK);
    CHECK_EQ_U64(test, desk_ask_bench_count(&act_bench, ASSIST_LEASE_EXPIRED), 1);
}

static void t_desk_ask_report_bad_args_and_fold_validation(ctest_t *test) {
    desk_ask_pair pair;
    assist_desk_caller_set bad_caller = {.person = 5u, .enabled = 2u};
    ev_head bad_head = {.kind = ASSIST_DESK_CALLER_SET, .len = sizeof bad_caller};
    desk_ask_setup_act(test);
    CHECK(test, desk_ask_seed_plain(8u, 1800000100, "Args check", &pair));
    CHECK_EQ_I64(test, desk_ask_act_claim(1u, 0, "{\"extra\":1}"), EVTEST_OK);
    CHECK_EQ_STR(test, act_bench.reply_text, "invalid_argument");
    CHECK_EQ_I64(test, desk_ask_act_report(2u, 0, "{\"job_id\":\"01\",\"job_id\":\"02\"}"), EVTEST_OK);
    CHECK_EQ_STR(test, act_bench.reply_text, "invalid_argument");
    desk_ask_init(&act_folded);
    CHECK(test, desk_ask_fold(&act_folded, &bad_head, &bad_caller));
    CHECK_EQ_U64(test, desk_ask_unapplied_count(&act_folded), 1);
    CHECK(test, desk_ask_bench_records_valid(&act_bench));
}

static char act_long_text[5001];

static void t_desk_ask_claim_refuses_untypeable_and_too_long_without_text(ctest_t *test) {
    static const char bad_text[] = "MarkerX \xE2\x80\xAE\xE2\x81\xA9\r";
    uint8_t job_id[ASSIST_ID_BYTES], pub_id[ASSIST_ID_BYTES];
    desk_ask_bench_job_spec bad_spec = {.num = 11u, .channel = 7u, .approved = 1u, .due_utc = 1800000100,
                                        .text = bad_text, .playbook_byte = 0xAAu};
    desk_ask_bench_job_spec long_spec = {.num = 12u, .channel = 7u, .approved = 1u, .due_utc = 1800000100,
                                         .text = act_long_text, .playbook_byte = 0xAAu};
    memset(act_long_text, '"', 5000u);
    act_long_text[5000] = '\0';
    desk_ask_setup_act(test);
    CHECK(test, desk_ask_bench_seed_job(&bad_spec, job_id, pub_id));
    CHECK_EQ_I64(test, desk_ask_act_claim(1u, 0, "{}"), EVTEST_OK);
    CHECK_EQ_U64(test, act_bench.reply_error, 1u);
    CHECK_EQ_STR(test, act_bench.reply_text, "bad_content: text not typeable (3 characters)");
    CHECK(test, strstr(act_bench.reply_text, "MarkerX") == NULL);
    CHECK_EQ_U64(test, desk_ask_bench_count(&act_bench, ASSIST_JOB_CLAIMED), 0u);
    desk_ask_bench_reset_facts(&act_bench);
    CHECK_EQ_I64(test, desk_ask_bench_set_caller(&act_bench, DESK_ASK_BENCH_WORKER, 1u), EVTEST_OK);
    CHECK(test, desk_ask_bench_seed_job(&long_spec, job_id, pub_id));
    CHECK_EQ_I64(test, desk_ask_act_claim(2u, 0, "{}"), EVTEST_OK);
    CHECK_EQ_U64(test, act_bench.reply_error, 1u);
    CHECK_EQ_STR(test, act_bench.reply_text, "bad_content: field object exceeds 8192 bytes");
    CHECK_EQ_U64(test, desk_ask_bench_count(&act_bench, ASSIST_JOB_CLAIMED), 0u);
}

CTEST_SUITE("desk_ask_actions",
            {"claim_none_and_reoffer_same_job", t_desk_ask_claim_none_and_reoffer_same_job},
            {"claim_refuses_images_and_unapproved", t_desk_ask_claim_refuses_images_and_unapproved},
            {"claim_refuses_untypeable_and_too_long_without_text",
             t_desk_ask_claim_refuses_untypeable_and_too_long_without_text},
            {"report_live_and_repeat_idempotent", t_desk_ask_report_live_and_repeat_idempotent},
            {"report_refusals_and_zero_pub_id", t_desk_ask_report_refusals_and_zero_pub_id},
            {"renew_extends_and_delays_expiry", t_desk_ask_renew_extends_and_delays_expiry},
            {"report_bad_args_and_fold_validation", t_desk_ask_report_bad_args_and_fold_validation})
