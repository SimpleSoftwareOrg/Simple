#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/assist/manual/tests/manual_helpers.h"

static manual_fx_state_box manual_refusal_open_state;
static manual_fx_outcome_box manual_refusal_open_outcome;
static manual_open_req manual_refusal_open_req;

static void manual_refusal_open_prepare(uint8_t seed, uint8_t channel) {
    manual_fx_state_begin(&manual_refusal_open_state);
    manual_fx_state_mark(&manual_refusal_open_state);
    manual_fx_make_open_req(&manual_refusal_open_req, seed, channel, 1700000000);
}

static void manual_refusal_open_check_rejected(ctest_t *test, uint8_t reason) {
    CHECK(test, manual_fx_outcome_guard(&manual_refusal_open_outcome));
    CHECK(test, manual_fx_rejected(&manual_refusal_open_outcome.value, reason, NULL));
    CHECK(test, manual_fx_state_guard_same(&manual_refusal_open_state));
}

static void t_open_refuses_null_outcome(ctest_t *test) {
    manual_refusal_open_prepare(1, 6);
    CHECK(test, !manual_open(&manual_refusal_open_state.value, &manual_refusal_open_req, NULL));
    CHECK(test, manual_fx_state_guard_same(&manual_refusal_open_state));
}

static void t_open_refuses_null_state(ctest_t *test) {
    manual_refusal_open_prepare(2, 6);
    manual_fx_outcome_begin(&manual_refusal_open_outcome);
    CHECK(test, !manual_open(NULL, &manual_refusal_open_req, &manual_refusal_open_outcome.value));
    CHECK(test, manual_fx_outcome_guard(&manual_refusal_open_outcome));
    CHECK(test, manual_fx_rejected(&manual_refusal_open_outcome.value, ASSIST_REJECTED_BAD_FIELD, NULL));
}

static void t_open_refuses_null_request(ctest_t *test) {
    manual_refusal_open_prepare(3, 6);
    manual_fx_outcome_begin(&manual_refusal_open_outcome);
    CHECK(test, !manual_open(&manual_refusal_open_state.value, NULL, &manual_refusal_open_outcome.value));
    CHECK(test, manual_fx_rejected(&manual_refusal_open_outcome.value, ASSIST_REJECTED_BAD_FIELD, NULL));
    CHECK(test, manual_fx_state_guard_same(&manual_refusal_open_state));
}

static void t_open_refuses_channel_zero(ctest_t *test) {
    manual_refusal_open_prepare(4, 6);
    manual_refusal_open_req.due.channel = 0;
    manual_fx_outcome_begin(&manual_refusal_open_outcome);
    CHECK(test, !manual_open(&manual_refusal_open_state.value, &manual_refusal_open_req,
                            &manual_refusal_open_outcome.value));
    manual_refusal_open_check_rejected(test, ASSIST_REJECTED_BAD_CHANNEL);
}

static void t_open_refuses_zero_revision(ctest_t *test) {
    manual_refusal_open_prepare(5, 6);
    manual_refusal_open_req.due.revision = 0;
    manual_fx_outcome_begin(&manual_refusal_open_outcome);
    CHECK(test, !manual_open(&manual_refusal_open_state.value, &manual_refusal_open_req,
                            &manual_refusal_open_outcome.value));
    manual_refusal_open_check_rejected(test, ASSIST_REJECTED_BAD_FIELD);
}

static void t_open_refuses_attempt_above_100(ctest_t *test) {
    manual_refusal_open_prepare(6, 6);
    manual_refusal_open_req.due.attempt = 101;
    manual_fx_outcome_begin(&manual_refusal_open_outcome);
    CHECK(test, !manual_open(&manual_refusal_open_state.value, &manual_refusal_open_req,
                            &manual_refusal_open_outcome.value));
    manual_refusal_open_check_rejected(test, ASSIST_REJECTED_BAD_FIELD);
}

static void t_open_refuses_zero_post_id(ctest_t *test) {
    manual_refusal_open_prepare(7, 6);
    memset(manual_refusal_open_req.due.post_id, 0, ASSIST_ID_BYTES);
    manual_fx_outcome_begin(&manual_refusal_open_outcome);
    CHECK(test, !manual_open(&manual_refusal_open_state.value, &manual_refusal_open_req,
                            &manual_refusal_open_outcome.value));
    manual_refusal_open_check_rejected(test, ASSIST_REJECTED_BAD_FIELD);
}

static void t_open_refuses_zero_approval_hash(ctest_t *test) {
    manual_refusal_open_prepare(8, 6);
    memset(manual_refusal_open_req.approval_hash, 0, ASSIST_HASH_BYTES);
    manual_fx_outcome_begin(&manual_refusal_open_outcome);
    CHECK(test, !manual_open(&manual_refusal_open_state.value, &manual_refusal_open_req,
                            &manual_refusal_open_outcome.value));
    manual_refusal_open_check_rejected(test, ASSIST_REJECTED_BAD_FIELD);
}

static void t_open_refuses_pub_id_mismatch(ctest_t *test) {
    manual_refusal_open_prepare(9, 6);
    memset(manual_refusal_open_req.due.pub_id, 0xAA, ASSIST_ID_BYTES);
    manual_fx_outcome_begin(&manual_refusal_open_outcome);
    CHECK(test, !manual_open(&manual_refusal_open_state.value, &manual_refusal_open_req,
                            &manual_refusal_open_outcome.value));
    manual_refusal_open_check_rejected(test, ASSIST_REJECTED_BAD_FIELD);
}

static void t_open_accepts_computed_pub_key_at_bounds(ctest_t *test) {
    uint8_t expected[ASSIST_ID_BYTES];
    assist_manual_opened opened;
    manual_refusal_open_prepare(10, 16);
    manual_refusal_open_req.due.revision = UINT32_MAX;
    manual_refusal_open_req.due.attempt = 100;
    manual_fx_outcome_begin(&manual_refusal_open_outcome);
    CHECK(test, manual_pub_key(manual_refusal_open_req.due.post_id, UINT32_MAX, 16, expected));
    CHECK(test, manual_open(&manual_refusal_open_state.value, &manual_refusal_open_req,
                            &manual_refusal_open_outcome.value));
    CHECK(test, manual_fx_outcome_guard(&manual_refusal_open_outcome));
    CHECK_EQ_U64(test, manual_refusal_open_outcome.value.status, MANUAL_OUTCOME_ACCEPTED);
    memcpy(&opened, manual_refusal_open_outcome.value.emits[0].payload, sizeof opened);
    CHECK_EQ_MEM(test, opened.pub_id, ASSIST_ID_BYTES, expected, ASSIST_ID_BYTES);
}

CTEST_SUITE("manual_refusal_open",
            {"open_refuses_null_outcome", t_open_refuses_null_outcome},
            {"open_refuses_null_state", t_open_refuses_null_state},
            {"open_refuses_null_request", t_open_refuses_null_request},
            {"open_refuses_channel_zero", t_open_refuses_channel_zero},
            {"open_refuses_zero_revision", t_open_refuses_zero_revision},
            {"open_refuses_attempt_above_100", t_open_refuses_attempt_above_100},
            {"open_refuses_zero_post_id", t_open_refuses_zero_post_id},
            {"open_refuses_zero_approval_hash", t_open_refuses_zero_approval_hash},
            {"open_refuses_pub_id_mismatch", t_open_refuses_pub_id_mismatch},
            {"open_accepts_computed_pub_key_at_bounds", t_open_accepts_computed_pub_key_at_bounds})
