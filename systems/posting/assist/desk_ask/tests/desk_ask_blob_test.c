#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"
#include "systems/posting/assist/desk_ask/tests/desk_ask_bench.h"

static desk_ask_bench blob_bench;
static char blob_args[256];
static char blob_wrong_args[256];

static void desk_ask_blob_open_claimed(ctest_t *test, const char *text, uint8_t job_id[ASSIST_ID_BYTES],
                                       uint8_t hash[ASSIST_HASH_BYTES]) {
    uint8_t pub_id[ASSIST_ID_BYTES];
    assist_job_claimed claimed;
    desk_ask_bench_job_spec spec = {.num = 1u, .channel = 7u, .approved = 1u, .due_utc = 1800000050,
                                    .text = text, .playbook_byte = 0xAAu};
    CHECK(test, desk_ask_bench_open(&blob_bench));
    CHECK_EQ_I64(test, desk_ask_bench_set_caller(&blob_bench, DESK_ASK_BENCH_WORKER, 1u), EVTEST_OK);
    CHECK(test, desk_ask_bench_seed_job(&spec, job_id, pub_id));
    CHECK_EQ_I64(test, desk_ask_bench_ask(&blob_bench,
                                          &(desk_ask_bench_call){.tool = 0u, .caller = 4u,
                                                                 .person = DESK_ASK_BENCH_WORKER,
                                                                 .conn = 1u, .args = "{}"}), EVTEST_OK);
    CHECK_EQ_U64(test, blob_bench.reply_error, 0u);
    CHECK(test, desk_ask_bench_claimed(&blob_bench, &claimed));
    CHECK_EQ_U64(test, claimed.lease_seq, 1u);
    CHECK(test, sha256_of(text, strlen(text), hash));
}

static void t_desk_ask_blob_returns_exact_text_of_held_job(ctest_t *test) {
    static const char body[] = "Approved desk copy\nSecond line.";
    static const char expected[] = "{\"body_text\":\"Approved desk copy\\nSecond line.\"}";
    uint8_t job_id[ASSIST_ID_BYTES], hash[ASSIST_HASH_BYTES];
    char job_hex[33], hash_hex[65];
    assist_desk_blob_audited audit;
    desk_ask_blob_open_claimed(test, body, job_id, hash);
    CHECK(test, sha256_of(expected, sizeof expected - 1u, hash));
    desk_ask_bench_hex(job_id, ASSIST_ID_BYTES, job_hex);
    desk_ask_bench_hex(hash, ASSIST_HASH_BYTES, hash_hex);
    (void)snprintf(blob_args, sizeof blob_args,
                   "{\"job_id\":\"%s\",\"lease_seq\":1,\"hash\":\"%s\"}", job_hex, hash_hex);
    CHECK_EQ_I64(test, desk_ask_bench_ask(&blob_bench,
                                          &(desk_ask_bench_call){.tool = 12u, .caller = 4u,
                                                                 .person = DESK_ASK_BENCH_WORKER,
                                                                 .conn = 2u, .args = blob_args}), EVTEST_OK);
    CHECK_EQ_U64(test, blob_bench.reply_error, 0u);
    CHECK_EQ_STR(test, blob_bench.reply_text, expected);
    CHECK(test, desk_ask_bench_blob_audit(&blob_bench, &audit));
    CHECK_EQ_U64(test, audit.action, 0u);
    CHECK_EQ_U64(test, audit.outcome, 1u);
    CHECK_EQ_U64(test, audit.reason, 0u);
    CHECK_EQ_U64(test, audit.person, DESK_ASK_BENCH_WORKER);
    CHECK(test, desk_ask_bench_records_valid(&blob_bench));
}

static void t_desk_ask_blob_hides_other_hashes_and_jobs_identically(ctest_t *test) {
    uint8_t job_id[ASSIST_ID_BYTES], hash[ASSIST_HASH_BYTES], other_hash[ASSIST_HASH_BYTES];
    uint8_t missing_job[ASSIST_ID_BYTES];
    char job_hex[33], missing_hex[33], other_hex[65];
    desk_ask_blob_open_claimed(test, "Held text", job_id, hash);
    CHECK(test, sha256_of("Other text", 10u, other_hash));
    desk_ask_bench_id(missing_job, 0x99u, 9u);
    desk_ask_bench_hex(job_id, ASSIST_ID_BYTES, job_hex);
    desk_ask_bench_hex(missing_job, ASSIST_ID_BYTES, missing_hex);
    desk_ask_bench_hex(other_hash, ASSIST_HASH_BYTES, other_hex);
    (void)snprintf(blob_args, sizeof blob_args,
                   "{\"job_id\":\"%s\",\"lease_seq\":1,\"hash\":\"%s\"}", job_hex, other_hex);
    (void)snprintf(blob_wrong_args, sizeof blob_wrong_args,
                   "{\"job_id\":\"%s\",\"lease_seq\":1,\"hash\":\"%s\"}", missing_hex, other_hex);
    CHECK_EQ_I64(test, desk_ask_bench_ask(&blob_bench,
                                          &(desk_ask_bench_call){.tool = 12u, .caller = 4u,
                                                                 .person = DESK_ASK_BENCH_WORKER,
                                                                 .conn = 2u, .args = blob_args}), EVTEST_OK);
    CHECK_EQ_U64(test, blob_bench.reply_error, 1u);
    CHECK_EQ_STR(test, blob_bench.reply_text, "not_found");
    CHECK_EQ_I64(test, desk_ask_bench_ask(&blob_bench,
                                          &(desk_ask_bench_call){.tool = 12u, .caller = 4u,
                                                                 .person = DESK_ASK_BENCH_WORKER,
                                                                 .conn = 3u, .args = blob_wrong_args}), EVTEST_OK);
    CHECK_EQ_U64(test, blob_bench.reply_error, 1u);
    CHECK_EQ_STR(test, blob_bench.reply_text, "not_found");
    CHECK(test, desk_ask_bench_records_valid(&blob_bench));
}

static void t_desk_ask_blob_refuses_other_worker_wrong_seq_and_person(ctest_t *test) {
    uint8_t job_id[ASSIST_ID_BYTES], hash[ASSIST_HASH_BYTES];
    char job_hex[33], hash_hex[65];
    desk_ask_blob_open_claimed(test, "Secret held", job_id, hash);
    CHECK_EQ_I64(test, desk_ask_bench_set_caller(&blob_bench, 88u, 1u), EVTEST_OK);
    desk_ask_bench_hex(job_id, ASSIST_ID_BYTES, job_hex);
    desk_ask_bench_hex(hash, ASSIST_HASH_BYTES, hash_hex);
    (void)snprintf(blob_args, sizeof blob_args,
                   "{\"job_id\":\"%s\",\"lease_seq\":1,\"hash\":\"%s\"}", job_hex, hash_hex);
    CHECK_EQ_I64(test, desk_ask_bench_ask(&blob_bench,
                                          &(desk_ask_bench_call){.tool = 12u, .caller = 4u,
                                                                 .person = 88u, .conn = 2u, .args = blob_args}),
                 EVTEST_OK);
    CHECK_EQ_STR(test, blob_bench.reply_text, "not_found");
    CHECK_EQ_I64(test, desk_ask_bench_ask(&blob_bench,
                                          &(desk_ask_bench_call){.tool = 12u, .caller = 1u,
                                                                 .person = DESK_ASK_BENCH_WORKER,
                                                                 .conn = 3u, .args = blob_args}), EVTEST_OK);
    CHECK_EQ_STR(test, blob_bench.reply_text, "not_allowed");
    (void)snprintf(blob_wrong_args, sizeof blob_wrong_args,
                   "{\"job_id\":\"%s\",\"lease_seq\":2,\"hash\":\"%s\"}", job_hex, hash_hex);
    CHECK_EQ_I64(test, desk_ask_bench_ask(&blob_bench,
                                          &(desk_ask_bench_call){.tool = 12u, .caller = 4u,
                                                                 .person = DESK_ASK_BENCH_WORKER,
                                                                 .conn = 4u, .args = blob_wrong_args}), EVTEST_OK);
    CHECK_EQ_STR(test, blob_bench.reply_text, "not_found");
}

static void t_desk_ask_blob_expires_stale_lease_and_checks_args(ctest_t *test) {
    uint8_t job_id[ASSIST_ID_BYTES], hash[ASSIST_HASH_BYTES];
    char job_hex[33], hash_hex[65];
    assist_lease_expired expired;
    desk_ask_blob_open_claimed(test, "Expiring copy", job_id, hash);
    desk_ask_bench_hex(job_id, ASSIST_ID_BYTES, job_hex);
    desk_ask_bench_hex(hash, ASSIST_HASH_BYTES, hash_hex);
    (void)snprintf(blob_args, sizeof blob_args,
                   "{\"job_id\":\"%s\",\"lease_seq\":1,\"hash\":\"%s\",\"extra\":1}", job_hex, hash_hex);
    CHECK_EQ_I64(test, desk_ask_bench_ask(&blob_bench,
                                          &(desk_ask_bench_call){.tool = 12u, .caller = 4u,
                                                                 .person = DESK_ASK_BENCH_WORKER,
                                                                 .conn = 2u, .args = blob_args}), EVTEST_OK);
    CHECK_EQ_STR(test, blob_bench.reply_text, "invalid_argument");
    (void)snprintf(blob_args, sizeof blob_args,
                   "{\"job_id\":\"%s\",\"lease_seq\":1,\"hash\":\"%s\"}", job_hex, hash_hex);
    CHECK_EQ_I64(test, desk_ask_bench_ask(&blob_bench,
                                          &(desk_ask_bench_call){.tool = 12u, .caller = 4u,
                                                                 .person = DESK_ASK_BENCH_WORKER,
                                                                 .conn = 3u,
                                                                 .now_utc = DESK_ASK_BENCH_START_UTC + 900,
                                                                 .args = blob_args}), EVTEST_OK);
    CHECK_EQ_STR(test, blob_bench.reply_text, "lease_lost");
    CHECK(test, desk_ask_bench_expired(&blob_bench, &expired));
    CHECK_EQ_U64(test, expired.lease_seq, 1u);
}

static void desk_ask_blob_seed_event(void) {
    posting_content_event *item = &desk_ask_bench_content()->events[0];
    item->used = 1u;
    desk_ask_bench_id(item->event_id, 0x20u, 1u);
    item->has_core = 1u;
    item->start_utc = 1800127800;
    item->end_utc = 1800149400;
    item->has_name = 1u;
    item->name_len = 9u;
    memcpy(item->name, "Night Set", 9u);
    item->has_content = 1u;
    item->djs_bytes = 8u;
    memcpy(item->djs, "DJ Alpha", 8u);
    desk_ask_bench_content()->has_zone = 1u;
    desk_ask_bench_content()->zone = (editorial_rule_zone_set){
        .std_offset_s = 7200, .dst_offset_s = 7200};
}

static void desk_ask_blob_call_tool(uint16_t tool, uint64_t conn, const char *args) {
    (void)desk_ask_bench_ask(&blob_bench,
                             &(desk_ask_bench_call){.tool = tool, .caller = 4u,
                                                    .person = DESK_ASK_BENCH_WORKER, .conn = conn, .args = args});
}

static void t_desk_ask_blob_returns_full_field_object_and_stale_refuses(ctest_t *test) {
    static const char expected[] =
        "{\"title\":\"Night Set\",\"body_text\":\"Approved body\",\"event_date\":\"2027-01-16\","
        "\"event_time\":\"21:30-03:30\",\"lineup\":\"DJ Alpha\"}";
    uint8_t job_id[ASSIST_ID_BYTES], pub_id[ASSIST_ID_BYTES], hash[ASSIST_HASH_BYTES];
    char job_hex[33], hash_hex[65];
    desk_ask_bench_job_spec spec = {.num = 1u, .channel = 7u, .approved = 1u, .due_utc = 1800000050,
                                    .text = "Approved body", .playbook_byte = 0xAAu};
    CHECK(test, desk_ask_bench_open(&blob_bench));
    desk_ask_blob_seed_event();
    CHECK_EQ_I64(test, desk_ask_bench_set_caller(&blob_bench, DESK_ASK_BENCH_WORKER, 1u), EVTEST_OK);
    CHECK(test, desk_ask_bench_seed_job(&spec, job_id, pub_id));
    CHECK(test, sha256_of(expected, sizeof expected - 1u, hash));
    desk_ask_bench_hex(job_id, ASSIST_ID_BYTES, job_hex);
    desk_ask_bench_hex(hash, ASSIST_HASH_BYTES, hash_hex);
    desk_ask_blob_call_tool(0u, 1u, "{}");
    CHECK(test, strstr(blob_bench.reply_text, hash_hex) != NULL);
    (void)snprintf(blob_args, sizeof blob_args,
                   "{\"job_id\":\"%s\",\"lease_seq\":1,\"hash\":\"%s\"}", job_hex, hash_hex);
    desk_ask_blob_call_tool(12u, 2u, blob_args);
    CHECK_EQ_STR(test, blob_bench.reply_text, expected);
    desk_ask_bench_content()->posts[0].state = EDITORIAL_POST_STALE_STATE;
    desk_ask_blob_call_tool(12u, 3u, blob_args);
    CHECK_EQ_STR(test, blob_bench.reply_text, "not_found");
}

CTEST_SUITE("desk_ask_blob",
            {"returns_exact_text_of_held_job", t_desk_ask_blob_returns_exact_text_of_held_job},
            {"hides_other_hashes_and_jobs_identically", t_desk_ask_blob_hides_other_hashes_and_jobs_identically},
            {"refuses_other_worker_wrong_seq_and_person", t_desk_ask_blob_refuses_other_worker_wrong_seq_and_person},
            {"expires_stale_lease_and_checks_args", t_desk_ask_blob_expires_stale_lease_and_checks_args},
            {"returns_full_field_object_and_stale_refuses", t_desk_ask_blob_returns_full_field_object_and_stale_refuses})
