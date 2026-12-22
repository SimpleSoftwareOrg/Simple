#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/assist/desk_jobs/tests/desk_jobs_helpers.h"

static desk_jobs_state desk_jobs_arg_state;
static desk_jobs_state desk_jobs_arg_saved;
static desk_jobs_outcome desk_jobs_arg_outcome;
static uint8_t desk_jobs_arg_key[ASSIST_ID_BYTES];
static uint8_t desk_jobs_arg_sentinel[ASSIST_ID_BYTES];
static uint8_t desk_jobs_arg_post[ASSIST_ID_BYTES];

static void desk_jobs_arg_snapshot(void) {
    memcpy(&desk_jobs_arg_saved, &desk_jobs_arg_state, sizeof desk_jobs_arg_state);
}

static void desk_jobs_arg_expect_state_same(ctest_t *test) {
    CHECK(test, memcmp(&desk_jobs_arg_state, &desk_jobs_arg_saved, sizeof desk_jobs_arg_state) == 0);
}

static void desk_jobs_arg_expect_reject(ctest_t *test, uint8_t reason) {
    assist_rejected rejected;
    CHECK_EQ_U64(test, desk_jobs_arg_outcome.status, DESK_OUTCOME_REJECTED);
    CHECK_EQ_U64(test, desk_jobs_arg_outcome.reason, reason);
    CHECK_EQ_U64(test, desk_jobs_arg_outcome.emit_count, 1);
    CHECK_EQ_U64(test, desk_jobs_arg_outcome.emits[0].kind, ASSIST_REJECTED);
    CHECK_EQ_U64(test, desk_jobs_arg_outcome.emits[0].len, 24);
    memcpy(&rejected, desk_jobs_arg_outcome.emits[0].payload, sizeof rejected);
    CHECK_EQ_U64(test, rejected.reason, reason);
    CHECK_EQ_U64(test, rejected.subject[0], 0);
    CHECK_EQ_U64(test, desk_jobs_arg_outcome.emits[1].kind, 0);
    CHECK_EQ_U64(test, desk_jobs_arg_outcome.emits[1].len, 0);
    CHECK_EQ_U64(test, desk_jobs_arg_outcome.emits[1].payload[0], 0);
    CHECK_EQ_U64(test, desk_jobs_arg_outcome.emits[1].payload[DESK_EMIT_PAYLOAD_MAX - 1], 0);
}

static void t_desk_jobs_arg_set_identity_refuses_null_state(ctest_t *test) {
    desk_jobs_init(&desk_jobs_arg_state);
    CHECK(test, !desk_jobs_set_identity(NULL, HELPER_DESK_ID));
    CHECK_EQ_U64(test, desk_jobs_arg_state.desk_identity, 0);
}

static void t_desk_jobs_arg_set_lease_refuses_null_state(ctest_t *test) {
    desk_jobs_init(&desk_jobs_arg_state);
    CHECK(test, !desk_jobs_set_lease_minutes(NULL, DESK_LEASE_MINUTES_DEFAULT));
    CHECK_EQ_U64(test, desk_jobs_arg_state.lease_minutes, 15);
}

static void t_desk_jobs_arg_pub_key_refuses_null_and_bad_channel(ctest_t *test) {
    helper_fill_id(desk_jobs_arg_post, 0x22, 1);
    memset(desk_jobs_arg_sentinel, 0x5A, sizeof desk_jobs_arg_sentinel);
    memcpy(desk_jobs_arg_key, desk_jobs_arg_sentinel, sizeof desk_jobs_arg_key);
    CHECK(test, !desk_jobs_pub_key(NULL, 1, HELPER_CHANNEL, desk_jobs_arg_key));
    CHECK_EQ_MEM(test, desk_jobs_arg_key, sizeof desk_jobs_arg_key,
                 desk_jobs_arg_sentinel, sizeof desk_jobs_arg_sentinel);
    CHECK(test, !desk_jobs_pub_key(desk_jobs_arg_post, 1, HELPER_CHANNEL, NULL));
    CHECK(test, !desk_jobs_pub_key(desk_jobs_arg_post, 1, 0, desk_jobs_arg_key));
    CHECK(test, !desk_jobs_pub_key(desk_jobs_arg_post, 1, 17, desk_jobs_arg_key));
    CHECK_EQ_MEM(test, desk_jobs_arg_key, sizeof desk_jobs_arg_key,
                 desk_jobs_arg_sentinel, sizeof desk_jobs_arg_sentinel);
}

static void t_desk_jobs_arg_job_key_refuses_null_and_zero_pub(ctest_t *test) {
    uint8_t zero[ASSIST_ID_BYTES] = {0};
    memset(desk_jobs_arg_sentinel, 0x5A, sizeof desk_jobs_arg_sentinel);
    memcpy(desk_jobs_arg_key, desk_jobs_arg_sentinel, sizeof desk_jobs_arg_key);
    CHECK(test, !desk_jobs_job_key(NULL, desk_jobs_arg_key));
    CHECK_EQ_MEM(test, desk_jobs_arg_key, sizeof desk_jobs_arg_key,
                 desk_jobs_arg_sentinel, sizeof desk_jobs_arg_sentinel);
    CHECK(test, !desk_jobs_job_key(desk_jobs_arg_post, NULL));
    CHECK(test, !desk_jobs_job_key(zero, desk_jobs_arg_key));
    CHECK_EQ_MEM(test, desk_jobs_arg_key, sizeof desk_jobs_arg_key,
                 desk_jobs_arg_sentinel, sizeof desk_jobs_arg_sentinel);
}

static void t_desk_jobs_arg_reason_text_refuses_unknown_reason(ctest_t *test) {
    CHECK_EQ_STR(test, desk_jobs_reason_text(13), "unknown desk job refusal");
    CHECK_EQ_STR(test, desk_jobs_reason_text(255), "unknown desk job refusal");
}

static void t_desk_jobs_arg_stop_reason_text_refuses_unknown_stop(ctest_t *test) {
    CHECK_EQ_STR(test, desk_jobs_stop_reason_text(12), "stop_unknown");
    CHECK_EQ_STR(test, desk_jobs_stop_reason_text(255), "stop_unknown");
}

static void t_desk_jobs_arg_playbook_name_refuses_null_empty_and_long(ctest_t *test) {
    char overlong[33];
    desk_playbook_req request;
    memset(&request, 0, sizeof request);
    request.channel = HELPER_CHANNEL;
    helper_fill_hash(request.playbook_hash, 0x33);
    memset(overlong, 'a', sizeof overlong);
    desk_jobs_init(&desk_jobs_arg_state);
    desk_jobs_arg_snapshot();
    request.playbook_name = NULL;
    request.name_bytes = 1;
    CHECK(test, !desk_jobs_set_playbook(&desk_jobs_arg_state, &request, &desk_jobs_arg_outcome));
    desk_jobs_arg_expect_reject(test, 11);
    request.playbook_name = "site_pb";
    request.name_bytes = 0;
    CHECK(test, !desk_jobs_set_playbook(&desk_jobs_arg_state, &request, &desk_jobs_arg_outcome));
    desk_jobs_arg_expect_reject(test, 11);
    request.playbook_name = overlong;
    request.name_bytes = 33;
    CHECK(test, !desk_jobs_set_playbook(&desk_jobs_arg_state, &request, &desk_jobs_arg_outcome));
    desk_jobs_arg_expect_reject(test, 11);
    desk_jobs_arg_expect_state_same(test);
}

static void t_desk_jobs_arg_playbook_name_refuses_bad_char_after_first(ctest_t *test) {
    desk_playbook_req request;
    memset(&request, 0, sizeof request);
    request.channel = HELPER_CHANNEL;
    helper_fill_hash(request.playbook_hash, 0x33);
    desk_jobs_init(&desk_jobs_arg_state);
    desk_jobs_arg_snapshot();
    request.playbook_name = "site-name";
    request.name_bytes = 9;
    CHECK(test, !desk_jobs_set_playbook(&desk_jobs_arg_state, &request, &desk_jobs_arg_outcome));
    desk_jobs_arg_expect_reject(test, 11);
    request.playbook_name = "7site";
    request.name_bytes = 5;
    CHECK(test, !desk_jobs_set_playbook(&desk_jobs_arg_state, &request, &desk_jobs_arg_outcome));
    desk_jobs_arg_expect_reject(test, 11);
    desk_jobs_arg_expect_state_same(test);
}

static void t_desk_jobs_arg_set_playbook_refuses_zero_hash(ctest_t *test) {
    desk_playbook_req request;
    memset(&request, 0, sizeof request);
    request.channel = HELPER_CHANNEL;
    request.playbook_name = "site_pb";
    request.name_bytes = 7;
    desk_jobs_init(&desk_jobs_arg_state);
    desk_jobs_arg_snapshot();
    CHECK(test, !desk_jobs_set_playbook(&desk_jobs_arg_state, &request, &desk_jobs_arg_outcome));
    desk_jobs_arg_expect_reject(test, 11);
    desk_jobs_arg_expect_state_same(test);
}

static void t_desk_jobs_arg_set_playbook_refuses_null_arguments(ctest_t *test) {
    desk_playbook_req request;
    memset(&request, 0, sizeof request);
    request.channel = HELPER_CHANNEL;
    request.playbook_name = "site_pb";
    request.name_bytes = 7;
    helper_fill_hash(request.playbook_hash, 0x33);
    desk_jobs_init(&desk_jobs_arg_state);
    desk_jobs_arg_snapshot();
    CHECK(test, !desk_jobs_set_playbook(&desk_jobs_arg_state, &request, NULL));
    CHECK(test, !desk_jobs_set_playbook(NULL, &request, &desk_jobs_arg_outcome));
    desk_jobs_arg_expect_reject(test, 11);
    CHECK(test, !desk_jobs_set_playbook(&desk_jobs_arg_state, NULL, &desk_jobs_arg_outcome));
    desk_jobs_arg_expect_reject(test, 11);
    desk_jobs_arg_expect_state_same(test);
}

static void t_desk_jobs_arg_set_playbook_refuses_bad_channel(ctest_t *test) {
    desk_playbook_req request;
    memset(&request, 0, sizeof request);
    request.playbook_name = "site_pb";
    request.name_bytes = 7;
    helper_fill_hash(request.playbook_hash, 0x33);
    desk_jobs_init(&desk_jobs_arg_state);
    desk_jobs_arg_snapshot();
    request.channel = 0;
    CHECK(test, !desk_jobs_set_playbook(&desk_jobs_arg_state, &request, &desk_jobs_arg_outcome));
    desk_jobs_arg_expect_reject(test, 4);
    request.channel = 17;
    CHECK(test, !desk_jobs_set_playbook(&desk_jobs_arg_state, &request, &desk_jobs_arg_outcome));
    desk_jobs_arg_expect_reject(test, 4);
    desk_jobs_arg_expect_state_same(test);
}

CTEST_SUITE("desk_jobs_arg_refusal",
            {"set_identity_refuses_null_state", t_desk_jobs_arg_set_identity_refuses_null_state},
            {"set_lease_refuses_null_state", t_desk_jobs_arg_set_lease_refuses_null_state},
            {"pub_key_refuses_null_and_bad_channel", t_desk_jobs_arg_pub_key_refuses_null_and_bad_channel},
            {"job_key_refuses_null_and_zero_pub", t_desk_jobs_arg_job_key_refuses_null_and_zero_pub},
            {"reason_text_refuses_unknown_reason", t_desk_jobs_arg_reason_text_refuses_unknown_reason},
            {"stop_reason_text_refuses_unknown_stop", t_desk_jobs_arg_stop_reason_text_refuses_unknown_stop},
            {"playbook_name_refuses_null_empty_and_long",
             t_desk_jobs_arg_playbook_name_refuses_null_empty_and_long},
            {"playbook_name_refuses_bad_char_after_first",
             t_desk_jobs_arg_playbook_name_refuses_bad_char_after_first},
            {"set_playbook_refuses_zero_hash", t_desk_jobs_arg_set_playbook_refuses_zero_hash},
            {"set_playbook_refuses_null_arguments", t_desk_jobs_arg_set_playbook_refuses_null_arguments},
            {"set_playbook_refuses_bad_channel", t_desk_jobs_arg_set_playbook_refuses_bad_channel})
