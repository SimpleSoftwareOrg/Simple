#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/sources/reviews_send/tests/reviews_send_bench.h"

typedef struct reviews_send_done_expect {
    uint8_t outcome;
    uint8_t reason;
    uint16_t http_status;
} reviews_send_done_expect;

static bool reviews_send_done_ended(sources_send_ended *out_ended) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!reviews_send_bench_find_kind(SOURCES_SEND_ENDED, 0U, &head, &payload)) return false;
    if (head.len < sizeof *out_ended) return false;
    memcpy(out_ended, payload, sizeof *out_ended);
    return true;
}

static const reviews_send_item *reviews_send_done_start(void) {
    sources_send_wanted wanted;
    const reviews_send_item *item;
    if (!reviews_send_bench_open()) return NULL;
    reviews_send_bench_make_wanted(0xe1U, 41U, 10U, &wanted);
    if (!reviews_send_bench_send_wanted(&wanted)) return NULL;
    item = reviews_send_find_reply(reviews_send_bench_book(), wanted.reply_id);
    if (item == NULL || !reviews_send_bench_go_for(item)) return NULL;
    return reviews_send_find_reply(reviews_send_bench_book(), wanted.reply_id);
}

static void reviews_send_done_make(outcall_done *event, uint8_t outcome, uint8_t attempts) {
    memset(event, 0, sizeof *event);
    event->service = SOURCES_SERVICE_REVIEWS_SEND;
    event->operation = SOURCES_OP_REPLY_REVIEW;
    event->outcome = outcome;
    event->attempts = attempts;
}

static bool reviews_send_done_step(const outcall_done *event, bool stored) {
    evtest_event wrapped = {.kind = SOURCES_OUTCALL_DONE, .len = sizeof *event, .payload = event,
                            .time_us = (int64_t)REVIEWS_SEND_BENCH_BASE_S * 1000000LL, .stored = stored};
    return evtest_kit_step(reviews_send_bench_kit(), &wrapped) == EVTEST_OK;
}

static void reviews_send_done_check(ctest_t *test, const outcall_done *input, bool stored,
                                    const reviews_send_done_expect *expect) {
    const reviews_send_item *item = reviews_send_done_start();
    outcall_done event = *input;
    sources_send_ended ended;
    uint8_t reply_id[16];
    CHECK(test, item != NULL);
    if (item == NULL) return;
    memcpy(reply_id, item->reply_id, sizeof reply_id);
    event.call = item->call;
    CHECK(test, reviews_send_done_step(&event, stored));
    CHECK_EQ_U64(test, evtest_output_count(&reviews_send_bench_kit()->bench), 1);
    CHECK_EQ_U64(test, reviews_send_bench_count_kind(SOURCES_SEND_ENDED), 1);
    CHECK_EQ_U64(test, reviews_send_bench_count_kind(SOURCES_CLOCK_WAKE), 0);
    CHECK_EQ_U64(test, reviews_send_bench_count_kind(SOURCES_OUTCALL_REQUEST_BLOBS), 0);
    CHECK(test, reviews_send_done_ended(&ended));
    CHECK_EQ_U64(test, ended.outcome, expect->outcome);
    CHECK_EQ_U64(test, ended.reason, expect->reason);
    CHECK_EQ_U64(test, ended.http_status, expect->http_status);
    CHECK_EQ_MEM(test, ended.reply_id, 16, reply_id, 16);
    CHECK_EQ_U64(test, reviews_send_pending_count(reviews_send_bench_book()), 0);
    CHECK(test, reviews_send_find_reply(reviews_send_bench_book(), reply_id) == NULL);
}

static void reviews_send_done_arg_set(outcall_done *event, const reviews_send_done_arg *done_arg) {
    memcpy(event->done_arg, done_arg, sizeof *done_arg);
}

static void t_reviews_send_refusal_done_ok_without_far_id_is_unknown(ctest_t *test) {
    outcall_done event;
    reviews_send_done_expect expect = {.outcome = 3, .reason = 4, .http_status = 200};
    reviews_send_done_make(&event, 0U, 1U);
    event.http_status = 200U;
    reviews_send_done_check(test, &event, false, &expect);
}

static void t_reviews_send_refusal_done_ok_with_zero_hash_is_unknown(ctest_t *test) {
    outcall_done event;
    reviews_send_done_arg done_arg;
    reviews_send_done_expect expect = {.outcome = 3, .reason = 4, .http_status = 200};
    memset(&done_arg, 0, sizeof done_arg);
    done_arg.has_far_id = 1U;
    reviews_send_done_make(&event, 0U, 1U);
    event.http_status = 200U;
    reviews_send_done_arg_set(&event, &done_arg);
    reviews_send_done_check(test, &event, false, &expect);
}

static void t_reviews_send_refusal_done_fail_reason_too_long_is_failed(ctest_t *test) {
    outcall_done event;
    reviews_send_done_arg done_arg;
    reviews_send_done_expect expect = {.outcome = 2, .reason = 5, .http_status = 413};
    memset(&done_arg, 0, sizeof done_arg);
    done_arg.fail_reason = 5U;
    reviews_send_done_make(&event, 1U, 1U);
    event.http_status = 413U;
    reviews_send_done_arg_set(&event, &done_arg);
    reviews_send_done_check(test, &event, false, &expect);
}

static void t_reviews_send_refusal_done_fail_reason_above_range_is_unknown(ctest_t *test) {
    outcall_done event;
    reviews_send_done_arg done_arg;
    reviews_send_done_expect expect = {.outcome = 3, .reason = 4, .http_status = 200};
    memset(&done_arg, 0, sizeof done_arg);
    done_arg.fail_reason = 6U;
    reviews_send_done_make(&event, 9U, 1U);
    event.http_status = 200U;
    reviews_send_done_arg_set(&event, &done_arg);
    reviews_send_done_check(test, &event, false, &expect);
}

static void t_reviews_send_refusal_done_limited_without_attempt_is_failed(ctest_t *test) {
    outcall_done event;
    reviews_send_done_expect expect = {.outcome = 2, .reason = 4, .http_status = 429};
    reviews_send_done_make(&event, 7U, 0U);
    event.http_status = 429U;
    reviews_send_done_check(test, &event, false, &expect);
}

static void t_reviews_send_refusal_done_limited_with_attempt_is_unknown(ctest_t *test) {
    outcall_done event;
    reviews_send_done_expect expect = {.outcome = 3, .reason = 4, .http_status = 429};
    reviews_send_done_make(&event, 7U, 1U);
    event.http_status = 429U;
    reviews_send_done_check(test, &event, false, &expect);
}

static void t_reviews_send_refusal_done_lost_is_unknown_lost(ctest_t *test) {
    outcall_done event;
    reviews_send_done_arg done_arg;
    reviews_send_done_expect expect = {.outcome = 3, .reason = 2, .http_status = 0};
    memset(&done_arg, 0, sizeof done_arg);
    done_arg.unk_reason = 1U;
    reviews_send_done_make(&event, 10U, 1U);
    reviews_send_done_arg_set(&event, &done_arg);
    reviews_send_done_check(test, &event, false, &expect);
}

static void t_reviews_send_refusal_done_unk_reason_lease_kept(ctest_t *test) {
    outcall_done event;
    reviews_send_done_arg done_arg;
    reviews_send_done_expect expect = {.outcome = 3, .reason = 5, .http_status = 0};
    memset(&done_arg, 0, sizeof done_arg);
    done_arg.unk_reason = 5U;
    reviews_send_done_make(&event, 9U, 1U);
    reviews_send_done_arg_set(&event, &done_arg);
    reviews_send_done_check(test, &event, false, &expect);
}

static void t_reviews_send_refusal_done_unk_reason_zero_is_bad_answer(ctest_t *test) {
    outcall_done event;
    reviews_send_done_expect expect = {.outcome = 3, .reason = 4, .http_status = 0};
    reviews_send_done_make(&event, 9U, 1U);
    reviews_send_done_check(test, &event, false, &expect);
}

static void t_reviews_send_refusal_done_unk_reason_above_lease_is_bad_answer(ctest_t *test) {
    outcall_done event;
    reviews_send_done_arg done_arg;
    reviews_send_done_expect expect = {.outcome = 3, .reason = 4, .http_status = 0};
    memset(&done_arg, 0, sizeof done_arg);
    done_arg.unk_reason = 6U;
    reviews_send_done_make(&event, 9U, 1U);
    reviews_send_done_arg_set(&event, &done_arg);
    reviews_send_done_check(test, &event, false, &expect);
}

static void t_reviews_send_refusal_done_status_600_clamped_to_zero(ctest_t *test) {
    outcall_done event;
    reviews_send_done_arg done_arg;
    reviews_send_done_expect expect = {.outcome = 3, .reason = 4, .http_status = 0};
    memset(&done_arg, 0, sizeof done_arg);
    done_arg.unk_reason = 4U;
    reviews_send_done_make(&event, 9U, 1U);
    event.http_status = 600U;
    reviews_send_done_arg_set(&event, &done_arg);
    reviews_send_done_check(test, &event, true, &expect);
}

static void t_reviews_send_refusal_done_wrong_service_ignored(ctest_t *test) {
    const reviews_send_item *item = reviews_send_done_start();
    outcall_done event;
    CHECK(test, item != NULL);
    if (item == NULL) return;
    reviews_send_done_make(&event, 0U, 1U);
    event.call = item->call;
    event.service = SOURCES_SERVICE_TELEGRAM;
    CHECK(test, reviews_send_done_step(&event, false));
    CHECK_EQ_U64(test, evtest_output_count(&reviews_send_bench_kit()->bench), 0);
    CHECK_EQ_U64(test, item->state, 3);
    CHECK_EQ_U64(test, reviews_send_pending_count(reviews_send_bench_book()), 1);
}

static void t_reviews_send_refusal_done_unknown_call_ignored(ctest_t *test) {
    const reviews_send_item *item = reviews_send_done_start();
    outcall_done event;
    CHECK(test, item != NULL);
    if (item == NULL) return;
    reviews_send_done_make(&event, 0U, 1U);
    event.call = 999U;
    CHECK(test, reviews_send_done_step(&event, false));
    CHECK_EQ_U64(test, evtest_output_count(&reviews_send_bench_kit()->bench), 0);
    CHECK_EQ_U64(test, item->state, 3);
    CHECK_EQ_U64(test, reviews_send_pending_count(reviews_send_bench_book()), 1);
}

static void t_reviews_send_refusal_done_call_zero_ignored(ctest_t *test) {
    const reviews_send_item *item = reviews_send_done_start();
    outcall_done event;
    CHECK(test, item != NULL);
    if (item == NULL) return;
    reviews_send_done_make(&event, 0U, 1U);
    event.call = 0U;
    CHECK(test, reviews_send_done_step(&event, false));
    CHECK_EQ_U64(test, evtest_output_count(&reviews_send_bench_kit()->bench), 0);
    CHECK_EQ_U64(test, item->state, 3);
    CHECK_EQ_U64(test, reviews_send_pending_count(reviews_send_bench_book()), 1);
}

static void t_reviews_send_refusal_done_retry_above_max_clamped(ctest_t *test) {
    const reviews_send_item *item = reviews_send_done_start();
    outcall_done event;
    ev_head head;
    const unsigned char *payload = NULL;
    clock_wake wake;
    CHECK(test, item != NULL);
    if (item == NULL) return;
    reviews_send_done_make(&event, 7U, 1U);
    event.call = item->call;
    event.retry_after_s = 3601U;
    CHECK(test, reviews_send_done_step(&event, true));
    CHECK_EQ_U64(test, evtest_output_count(&reviews_send_bench_kit()->bench), 1);
    CHECK_EQ_U64(test, reviews_send_bench_count_kind(SOURCES_CLOCK_WAKE), 1);
    CHECK_EQ_U64(test, reviews_send_bench_count_kind(SOURCES_SEND_ENDED), 0);
    CHECK(test, reviews_send_bench_find_kind(SOURCES_CLOCK_WAKE, 0U, &head, &payload));
    CHECK_EQ_U64(test, head.len, 8);
    memcpy(&wake, payload, sizeof wake);
    CHECK_EQ_U64(test, wake.after_s, 3600);
    CHECK_EQ_U64(test, wake.from_s, 0);
    CHECK_EQ_U64(test, item->state, 4);
    CHECK_EQ_U64(test, item->left_s, 3600);
    CHECK_EQ_U64(test, item->call, 0);
    CHECK_EQ_U64(test, reviews_send_pending_count(reviews_send_bench_book()), 1);
}

static bool reviews_send_done_fold_want(const sources_send_wanted *second, uint8_t service,
                                        const uint8_t reply_id[16]) {
    reviews_send_arg arg;
    outcall_want event;
    evtest_event wrapped;
    memset(&arg, 0, sizeof arg);
    arg.send_seq = second->send_seq;
    memcpy(arg.reply_id, reply_id, 16U);
    memset(&event, 0, sizeof event);
    event.call = 2U;
    event.service = service;
    event.operation = SOURCES_OP_REPLY_REVIEW;
    event.budget_ms = REVIEWS_SEND_BUDGET_MS;
    event.attempts_max = 1U;
    memcpy(event.arg, &arg, sizeof arg);
    wrapped = (evtest_event){.kind = SOURCES_OUTCALL_WANT, .len = sizeof event, .payload = &event,
                             .time_us = (int64_t)REVIEWS_SEND_BENCH_BASE_S * 1000000LL, .stored = true};
    return evtest_kit_fold(reviews_send_bench_kit(), &wrapped) == EVTEST_OK;
}

static void t_reviews_send_refusal_want_wrong_service_fold_ignored(ctest_t *test) {
    sources_send_wanted first;
    sources_send_wanted second;
    const reviews_send_item *second_item;
    CHECK(test, reviews_send_bench_open());
    reviews_send_bench_make_wanted(0xf1U, 51U, 10U, &first);
    CHECK(test, reviews_send_bench_send_wanted(&first));
    reviews_send_bench_make_wanted(0xf2U, 52U, 20U, &second);
    CHECK(test, reviews_send_bench_send_wanted(&second));
    second_item = reviews_send_find_reply(reviews_send_bench_book(), second.reply_id);
    CHECK(test, second_item != NULL);
    CHECK_EQ_U64(test, second_item->state, 1);
    CHECK(test, reviews_send_done_fold_want(&second, SOURCES_SERVICE_TELEGRAM, second.reply_id));
    CHECK_EQ_U64(test, second_item->state, 1);
    CHECK_EQ_U64(test, reviews_send_pending_count(reviews_send_bench_book()), 2);
}

static void t_reviews_send_refusal_want_unknown_reply_fold_ignored(ctest_t *test) {
    static const uint8_t absent_reply[16] = {0x77, 0x77, 0x77, 0x77, 0x77, 0x77, 0x77, 0x77,
                                             0x77, 0x77, 0x77, 0x77, 0x77, 0x77, 0x77, 0x77};
    sources_send_wanted first;
    sources_send_wanted second;
    const reviews_send_item *second_item;
    CHECK(test, reviews_send_bench_open());
    reviews_send_bench_make_wanted(0xf3U, 53U, 10U, &first);
    CHECK(test, reviews_send_bench_send_wanted(&first));
    reviews_send_bench_make_wanted(0xf4U, 54U, 20U, &second);
    CHECK(test, reviews_send_bench_send_wanted(&second));
    second_item = reviews_send_find_reply(reviews_send_bench_book(), second.reply_id);
    CHECK(test, second_item != NULL);
    CHECK_EQ_U64(test, second_item->state, 1);
    CHECK(test, reviews_send_done_fold_want(&second, SOURCES_SERVICE_REVIEWS_SEND, absent_reply));
    CHECK_EQ_U64(test, second_item->state, 1);
    CHECK_EQ_U64(test, reviews_send_pending_count(reviews_send_bench_book()), 2);
}

CTEST_SUITE("reviews_send_refusal_done",
            {"ok_without_far_id_is_unknown", t_reviews_send_refusal_done_ok_without_far_id_is_unknown},
            {"ok_with_zero_hash_is_unknown", t_reviews_send_refusal_done_ok_with_zero_hash_is_unknown},
            {"fail_reason_too_long_is_failed", t_reviews_send_refusal_done_fail_reason_too_long_is_failed},
            {"fail_reason_above_range_is_unknown",
             t_reviews_send_refusal_done_fail_reason_above_range_is_unknown},
            {"limited_without_attempt_is_failed", t_reviews_send_refusal_done_limited_without_attempt_is_failed},
            {"limited_with_attempt_is_unknown", t_reviews_send_refusal_done_limited_with_attempt_is_unknown},
            {"lost_is_unknown_lost", t_reviews_send_refusal_done_lost_is_unknown_lost},
            {"unk_reason_lease_kept", t_reviews_send_refusal_done_unk_reason_lease_kept},
            {"unk_reason_zero_is_bad_answer", t_reviews_send_refusal_done_unk_reason_zero_is_bad_answer},
            {"unk_reason_above_lease_is_bad_answer",
             t_reviews_send_refusal_done_unk_reason_above_lease_is_bad_answer},
            {"status_600_clamped_to_zero", t_reviews_send_refusal_done_status_600_clamped_to_zero},
            {"wrong_service_ignored", t_reviews_send_refusal_done_wrong_service_ignored},
            {"unknown_call_ignored", t_reviews_send_refusal_done_unknown_call_ignored},
            {"call_zero_ignored", t_reviews_send_refusal_done_call_zero_ignored},
            {"retry_above_max_clamped", t_reviews_send_refusal_done_retry_above_max_clamped},
            {"want_wrong_service_fold_ignored", t_reviews_send_refusal_want_wrong_service_fold_ignored},
            {"want_unknown_reply_fold_ignored", t_reviews_send_refusal_want_unknown_reply_fold_ignored})
