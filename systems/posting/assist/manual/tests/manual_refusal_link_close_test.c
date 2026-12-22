#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/assist/manual/tests/manual_helpers.h"

typedef struct manual_refusal_link_answer_box {
    uint64_t lead;
    manual_link_view value;
    uint64_t tail;
} manual_refusal_link_answer_box;

static manual_fx_state_box manual_refusal_link_state;
static manual_fx_outcome_box manual_refusal_link_outcome;
static manual_refusal_link_answer_box manual_refusal_link_answer;
static manual_link_req manual_refusal_link_req;
static manual_close_req manual_refusal_link_close_req;
static uint8_t manual_refusal_link_pub_id[ASSIST_ID_BYTES];
static char manual_refusal_link_long_url[513];
static const manual_link_view manual_refusal_link_zero_view = {0};
static const char manual_refusal_link_good_url[] = "https://posts.sample.example/events/42";

static void manual_refusal_link_answer_begin(void) {
    memset(&manual_refusal_link_answer.value, 0xA5, sizeof manual_refusal_link_answer.value);
    manual_refusal_link_answer.lead = 0x1234567890ABCDEFULL;
    manual_refusal_link_answer.tail = 0xFEDCBA0987654321ULL;
}

static void manual_refusal_link_answer_guard(ctest_t *test) {
    CHECK_EQ_U64(test, manual_refusal_link_answer.lead, 0x1234567890ABCDEFULL);
    CHECK_EQ_U64(test, manual_refusal_link_answer.tail, 0xFEDCBA0987654321ULL);
    CHECK_EQ_MEM(test, &manual_refusal_link_answer.value, sizeof manual_refusal_link_answer.value,
                 &manual_refusal_link_zero_view, sizeof manual_refusal_link_zero_view);
}

static void manual_refusal_link_make_req(const uint8_t *pub_id, uint32_t person, const char *url) {
    memset(&manual_refusal_link_req, 0, sizeof manual_refusal_link_req);
    if (pub_id != NULL) memcpy(manual_refusal_link_req.pub_id, pub_id, ASSIST_ID_BYTES);
    manual_refusal_link_req.now_utc = 1700000100;
    manual_refusal_link_req.person = person;
    manual_refusal_link_req.url = url;
    manual_refusal_link_req.url_bytes = url != NULL ? manual_fx_short(strlen(url)) : 0;
}

static void manual_refusal_link_make_close_req(const uint8_t *pub_id, uint32_t person, uint8_t reason) {
    memset(&manual_refusal_link_close_req, 0, sizeof manual_refusal_link_close_req);
    if (pub_id != NULL) memcpy(manual_refusal_link_close_req.pub_id, pub_id, ASSIST_ID_BYTES);
    manual_refusal_link_close_req.now_utc = 1700000200;
    manual_refusal_link_close_req.person = person;
    manual_refusal_link_close_req.close_reason = reason;
}

static void manual_refusal_link_open_one(void) {
    manual_fx_spec spec = {.seed = 11, .channel = 6, .due_utc = 1700000000};
    manual_fx_state_begin(&manual_refusal_link_state);
    (void)manual_fx_open_and_fold(&manual_refusal_link_state.value, &spec, manual_refusal_link_pub_id);
    manual_fx_state_mark(&manual_refusal_link_state);
}

static void t_record_link_refuses_null_outcome(ctest_t *test) {
    manual_refusal_link_open_one();
    manual_refusal_link_make_req(manual_refusal_link_pub_id, 5, manual_refusal_link_good_url);
    manual_refusal_link_answer_begin();
    CHECK(test, !manual_record_link(&manual_refusal_link_state.value, &manual_refusal_link_req,
                                   &manual_refusal_link_answer.value, NULL));
    manual_refusal_link_answer_guard(test);
    CHECK(test, manual_fx_state_guard_same(&manual_refusal_link_state));
}

static void t_record_link_refuses_null_state(ctest_t *test) {
    uint8_t pub_id[ASSIST_ID_BYTES];
    manual_fx_fill_id(pub_id, 12);
    manual_refusal_link_make_req(pub_id, 5, manual_refusal_link_good_url);
    manual_refusal_link_answer_begin();
    manual_fx_outcome_begin(&manual_refusal_link_outcome);
    CHECK(test, !manual_record_link(NULL, &manual_refusal_link_req, &manual_refusal_link_answer.value,
                                   &manual_refusal_link_outcome.value));
    manual_refusal_link_answer_guard(test);
    CHECK(test, manual_fx_outcome_guard(&manual_refusal_link_outcome));
    CHECK(test, manual_fx_rejected(&manual_refusal_link_outcome.value, ASSIST_REJECTED_BAD_FIELD, NULL));
}

static void t_record_link_refuses_null_request(ctest_t *test) {
    manual_fx_state_begin(&manual_refusal_link_state);
    manual_fx_state_mark(&manual_refusal_link_state);
    manual_refusal_link_answer_begin();
    manual_fx_outcome_begin(&manual_refusal_link_outcome);
    CHECK(test, !manual_record_link(&manual_refusal_link_state.value, NULL, &manual_refusal_link_answer.value,
                                   &manual_refusal_link_outcome.value));
    manual_refusal_link_answer_guard(test);
    CHECK(test, manual_fx_outcome_guard(&manual_refusal_link_outcome));
    CHECK(test, manual_fx_rejected(&manual_refusal_link_outcome.value, ASSIST_REJECTED_BAD_FIELD, NULL));
    CHECK(test, manual_fx_state_guard_same(&manual_refusal_link_state));
}

static void t_record_link_refuses_zero_pub_id(ctest_t *test) {
    manual_fx_state_begin(&manual_refusal_link_state);
    manual_fx_state_mark(&manual_refusal_link_state);
    manual_refusal_link_make_req(NULL, 5, manual_refusal_link_good_url);
    manual_refusal_link_answer_begin();
    manual_fx_outcome_begin(&manual_refusal_link_outcome);
    CHECK(test, !manual_record_link(&manual_refusal_link_state.value, &manual_refusal_link_req,
                                   &manual_refusal_link_answer.value, &manual_refusal_link_outcome.value));
    manual_refusal_link_answer_guard(test);
    CHECK(test, manual_fx_outcome_guard(&manual_refusal_link_outcome));
    CHECK(test, manual_fx_rejected(&manual_refusal_link_outcome.value, ASSIST_REJECTED_BAD_FIELD,
                                   manual_refusal_link_req.pub_id));
    CHECK(test, manual_fx_state_guard_same(&manual_refusal_link_state));
}

static void t_record_link_refuses_zero_person(ctest_t *test) {
    uint8_t pub_id[ASSIST_ID_BYTES];
    manual_fx_fill_id(pub_id, 13);
    manual_fx_state_begin(&manual_refusal_link_state);
    manual_fx_state_mark(&manual_refusal_link_state);
    manual_refusal_link_make_req(pub_id, 0, manual_refusal_link_good_url);
    manual_refusal_link_answer_begin();
    manual_fx_outcome_begin(&manual_refusal_link_outcome);
    CHECK(test, !manual_record_link(&manual_refusal_link_state.value, &manual_refusal_link_req,
                                   &manual_refusal_link_answer.value, &manual_refusal_link_outcome.value));
    manual_refusal_link_answer_guard(test);
    CHECK(test, manual_fx_outcome_guard(&manual_refusal_link_outcome));
    CHECK(test, manual_fx_rejected(&manual_refusal_link_outcome.value, ASSIST_REJECTED_BAD_FIELD, pub_id));
    CHECK(test, manual_fx_state_guard_same(&manual_refusal_link_state));
}

static void t_record_link_refuses_invalid_url(ctest_t *test) {
    uint8_t pub_id[ASSIST_ID_BYTES];
    manual_fx_fill_id(pub_id, 14);
    manual_fx_state_begin(&manual_refusal_link_state);
    manual_fx_state_mark(&manual_refusal_link_state);
    manual_refusal_link_make_req(pub_id, 5, NULL);
    manual_refusal_link_answer_begin();
    manual_fx_outcome_begin(&manual_refusal_link_outcome);
    CHECK(test, !manual_record_link(&manual_refusal_link_state.value, &manual_refusal_link_req,
                                   &manual_refusal_link_answer.value, &manual_refusal_link_outcome.value));
    manual_refusal_link_answer_guard(test);
    CHECK(test, manual_fx_outcome_guard(&manual_refusal_link_outcome));
    CHECK(test, manual_fx_rejected(&manual_refusal_link_outcome.value, ASSIST_REJECTED_BAD_FIELD, pub_id));
    CHECK(test, manual_fx_state_guard_same(&manual_refusal_link_state));
}

static void t_record_link_accepts_max_url(ctest_t *test) {
    manual_refusal_link_open_one();
    memset(manual_refusal_link_long_url, 'a', sizeof manual_refusal_link_long_url);
    memcpy(manual_refusal_link_long_url, "https://", 8);
    manual_refusal_link_make_req(manual_refusal_link_pub_id, 5, NULL);
    manual_refusal_link_req.url = manual_refusal_link_long_url;
    manual_refusal_link_req.url_bytes = 512;
    manual_refusal_link_answer_begin();
    manual_fx_outcome_begin(&manual_refusal_link_outcome);
    CHECK(test, manual_record_link(&manual_refusal_link_state.value, &manual_refusal_link_req,
                                  &manual_refusal_link_answer.value, &manual_refusal_link_outcome.value));
    CHECK(test, manual_fx_outcome_guard(&manual_refusal_link_outcome));
    CHECK_EQ_U64(test, manual_refusal_link_outcome.value.status, MANUAL_OUTCOME_ACCEPTED);
    CHECK_EQ_U64(test, manual_refusal_link_outcome.value.emit_count, 2);
    CHECK_EQ_U64(test, manual_refusal_link_answer.value.url_bytes, 512);
    CHECK(test, manual_fx_state_guard_same(&manual_refusal_link_state));
}

static void t_close_unposted_refuses_null_outcome(ctest_t *test) {
    manual_fx_state_begin(&manual_refusal_link_state);
    manual_fx_state_mark(&manual_refusal_link_state);
    manual_refusal_link_make_close_req(manual_refusal_link_pub_id, 5, ASSIST_MANUAL_CLOSE_CANCELLED);
    CHECK(test, !manual_close_unposted(&manual_refusal_link_state.value, &manual_refusal_link_close_req, NULL));
    CHECK(test, manual_fx_state_guard_same(&manual_refusal_link_state));
}

static void t_close_unposted_refuses_null_state(ctest_t *test) {
    manual_refusal_link_make_close_req(manual_refusal_link_pub_id, 5, ASSIST_MANUAL_CLOSE_CANCELLED);
    manual_fx_outcome_begin(&manual_refusal_link_outcome);
    CHECK(test, !manual_close_unposted(NULL, &manual_refusal_link_close_req, &manual_refusal_link_outcome.value));
    CHECK(test, manual_fx_outcome_guard(&manual_refusal_link_outcome));
    CHECK(test, manual_fx_rejected(&manual_refusal_link_outcome.value, ASSIST_REJECTED_BAD_FIELD, NULL));
}

static void t_close_unposted_refuses_null_request(ctest_t *test) {
    manual_fx_state_begin(&manual_refusal_link_state);
    manual_fx_state_mark(&manual_refusal_link_state);
    manual_fx_outcome_begin(&manual_refusal_link_outcome);
    CHECK(test, !manual_close_unposted(&manual_refusal_link_state.value, NULL, &manual_refusal_link_outcome.value));
    CHECK(test, manual_fx_outcome_guard(&manual_refusal_link_outcome));
    CHECK(test, manual_fx_rejected(&manual_refusal_link_outcome.value, ASSIST_REJECTED_BAD_FIELD, NULL));
    CHECK(test, manual_fx_state_guard_same(&manual_refusal_link_state));
}

static void t_close_unposted_refuses_zero_pub_id(ctest_t *test) {
    manual_fx_state_begin(&manual_refusal_link_state);
    manual_fx_state_mark(&manual_refusal_link_state);
    manual_refusal_link_make_close_req(NULL, 5, ASSIST_MANUAL_CLOSE_CANCELLED);
    manual_fx_outcome_begin(&manual_refusal_link_outcome);
    CHECK(test, !manual_close_unposted(&manual_refusal_link_state.value, &manual_refusal_link_close_req,
                                      &manual_refusal_link_outcome.value));
    CHECK(test, manual_fx_outcome_guard(&manual_refusal_link_outcome));
    CHECK(test, manual_fx_rejected(&manual_refusal_link_outcome.value, ASSIST_REJECTED_BAD_FIELD,
                                   manual_refusal_link_close_req.pub_id));
    CHECK(test, manual_fx_state_guard_same(&manual_refusal_link_state));
}

static void t_close_unposted_refuses_zero_person(ctest_t *test) {
    uint8_t pub_id[ASSIST_ID_BYTES];
    manual_fx_fill_id(pub_id, 15);
    manual_fx_state_begin(&manual_refusal_link_state);
    manual_fx_state_mark(&manual_refusal_link_state);
    manual_refusal_link_make_close_req(pub_id, 0, ASSIST_MANUAL_CLOSE_CANCELLED);
    manual_fx_outcome_begin(&manual_refusal_link_outcome);
    CHECK(test, !manual_close_unposted(&manual_refusal_link_state.value, &manual_refusal_link_close_req,
                                      &manual_refusal_link_outcome.value));
    CHECK(test, manual_fx_outcome_guard(&manual_refusal_link_outcome));
    CHECK(test, manual_fx_rejected(&manual_refusal_link_outcome.value, ASSIST_REJECTED_BAD_FIELD, pub_id));
    CHECK(test, manual_fx_state_guard_same(&manual_refusal_link_state));
}

static void t_close_unposted_refuses_reason_out_of_range(ctest_t *test) {
    uint8_t pub_id[ASSIST_ID_BYTES];
    manual_fx_fill_id(pub_id, 16);
    manual_fx_state_begin(&manual_refusal_link_state);
    manual_fx_state_mark(&manual_refusal_link_state);
    manual_refusal_link_make_close_req(pub_id, 5, 0);
    manual_fx_outcome_begin(&manual_refusal_link_outcome);
    CHECK(test, !manual_close_unposted(&manual_refusal_link_state.value, &manual_refusal_link_close_req,
                                      &manual_refusal_link_outcome.value));
    CHECK(test, manual_fx_outcome_guard(&manual_refusal_link_outcome));
    CHECK(test, manual_fx_rejected(&manual_refusal_link_outcome.value, ASSIST_REJECTED_BAD_FIELD, pub_id));
    manual_refusal_link_close_req.close_reason = 6;
    manual_fx_outcome_begin(&manual_refusal_link_outcome);
    CHECK(test, !manual_close_unposted(&manual_refusal_link_state.value, &manual_refusal_link_close_req,
                                      &manual_refusal_link_outcome.value));
    CHECK(test, manual_fx_rejected(&manual_refusal_link_outcome.value, ASSIST_REJECTED_BAD_FIELD, pub_id));
    CHECK(test, manual_fx_state_guard_same(&manual_refusal_link_state));
}

static void t_close_unposted_refuses_not_found(ctest_t *test) {
    uint8_t pub_id[ASSIST_ID_BYTES];
    manual_fx_fill_id(pub_id, 17);
    manual_fx_state_begin(&manual_refusal_link_state);
    manual_fx_state_mark(&manual_refusal_link_state);
    manual_refusal_link_make_close_req(pub_id, 5, ASSIST_MANUAL_CLOSE_CANCELLED);
    manual_fx_outcome_begin(&manual_refusal_link_outcome);
    CHECK(test, !manual_close_unposted(&manual_refusal_link_state.value, &manual_refusal_link_close_req,
                                      &manual_refusal_link_outcome.value));
    CHECK(test, manual_fx_outcome_guard(&manual_refusal_link_outcome));
    CHECK(test, manual_fx_rejected(&manual_refusal_link_outcome.value, ASSIST_REJECTED_NOT_FOUND, pub_id));
    CHECK(test, manual_fx_state_guard_same(&manual_refusal_link_state));
}

CTEST_SUITE("manual_refusal_link_close",
            {"record_link_refuses_null_outcome", t_record_link_refuses_null_outcome},
            {"record_link_refuses_null_state", t_record_link_refuses_null_state},
            {"record_link_refuses_null_request", t_record_link_refuses_null_request},
            {"record_link_refuses_zero_pub_id", t_record_link_refuses_zero_pub_id},
            {"record_link_refuses_zero_person", t_record_link_refuses_zero_person},
            {"record_link_refuses_invalid_url", t_record_link_refuses_invalid_url},
            {"record_link_accepts_max_url", t_record_link_accepts_max_url},
            {"close_unposted_refuses_null_outcome", t_close_unposted_refuses_null_outcome},
            {"close_unposted_refuses_null_state", t_close_unposted_refuses_null_state},
            {"close_unposted_refuses_null_request", t_close_unposted_refuses_null_request},
            {"close_unposted_refuses_zero_pub_id", t_close_unposted_refuses_zero_pub_id},
            {"close_unposted_refuses_zero_person", t_close_unposted_refuses_zero_person},
            {"close_unposted_refuses_reason_out_of_range", t_close_unposted_refuses_reason_out_of_range},
            {"close_unposted_refuses_not_found", t_close_unposted_refuses_not_found})
