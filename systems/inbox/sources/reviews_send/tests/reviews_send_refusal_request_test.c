#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/sources/reviews_send/tests/reviews_send_bench.h"

static bool reviews_send_request_result(outcall_result *out_result) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!reviews_send_bench_find_kind(SOURCES_OUTCALL_RESULT, 0U, &head, &payload)) return false;
    if (head.len < sizeof *out_result) return false;
    memcpy(out_result, payload, sizeof *out_result);
    return true;
}

static bool reviews_send_request_ended(sources_send_ended *out_ended) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!reviews_send_bench_find_kind(SOURCES_SEND_ENDED, 0U, &head, &payload)) return false;
    if (head.len < sizeof *out_ended) return false;
    memcpy(out_ended, payload, sizeof *out_ended);
    return true;
}

static const reviews_send_item *reviews_send_request_send(uint8_t tag, uint64_t send_seq,
                                                          uint8_t reply_id[16]) {
    sources_send_wanted wanted;
    const reviews_send_item *item;
    if (!reviews_send_bench_open()) return NULL;
    reviews_send_bench_make_wanted(tag, send_seq, 10U, &wanted);
    if (!reviews_send_bench_send_wanted(&wanted)) return NULL;
    if (reply_id != NULL) memcpy(reply_id, wanted.reply_id, 16U);
    item = reviews_send_find_reply(reviews_send_bench_book(), wanted.reply_id);
    return item;
}

static const reviews_send_item *reviews_send_request_in_flight(uint8_t tag, uint64_t send_seq,
                                                              uint8_t reply_id[16]) {
    const reviews_send_item *item = reviews_send_request_send(tag, send_seq, reply_id);
    if (item == NULL || !reviews_send_bench_go_for(item)) return NULL;
    return reviews_send_find_reply(reviews_send_bench_book(), reply_id);
}

static void reviews_send_request_make_go(const reviews_send_item *item, outcall_go *event) {
    reviews_send_arg arg;
    memset(event, 0, sizeof *event);
    memset(&arg, 0, sizeof arg);
    event->starts = 1U;
    event->call = item->call;
    event->service = SOURCES_SERVICE_REVIEWS_SEND;
    event->operation = SOURCES_OP_REPLY_REVIEW;
    event->budget_ms = REVIEWS_SEND_BUDGET_MS;
    event->attempt = 1U;
    arg.send_seq = item->send_seq;
    memcpy(arg.reply_id, item->reply_id, 16U);
    memcpy(event->arg, &arg, sizeof arg);
}

static bool reviews_send_request_go_step(const outcall_go *event, bool stored) {
    evtest_event wrapped = {.kind = SOURCES_OUTCALL_GO, .len = sizeof *event, .payload = event,
                            .time_us = (int64_t)REVIEWS_SEND_BENCH_BASE_S * 1000000LL, .stored = stored};
    return evtest_kit_step(reviews_send_bench_kit(), &wrapped) == EVTEST_OK;
}

static bool reviews_send_request_cancel_step(const sources_send_cancel *event, bool stored) {
    evtest_event wrapped = {.kind = SOURCES_SEND_CANCEL, .len = sizeof *event, .payload = event,
                            .time_us = (int64_t)REVIEWS_SEND_BENCH_BASE_S * 1000000LL, .stored = stored};
    return evtest_kit_step(reviews_send_bench_kit(), &wrapped) == EVTEST_OK;
}

static void reviews_send_request_expect_refused(ctest_t *test, const outcall_go *event) {
    outcall_result result;
    reviews_send_done_arg done_arg;
    CHECK(test, reviews_send_request_go_step(event, false));
    CHECK_EQ_U64(test, evtest_output_count(&reviews_send_bench_kit()->bench), 1);
    CHECK_EQ_U64(test, reviews_send_bench_count_kind(SOURCES_OUTCALL_RESULT), 1);
    CHECK_EQ_U64(test, reviews_send_bench_count_kind(SOURCES_OUTCALL_REQUEST_BLOBS), 0);
    CHECK_EQ_U64(test, reviews_send_bench_count_kind(SOURCES_SEND_ENDED), 0);
    CHECK(test, reviews_send_request_result(&result));
    memcpy(&done_arg, result.done_arg, sizeof done_arg);
    CHECK_EQ_U64(test, result.outcome, 1);
    CHECK_EQ_U64(test, result.http_status, 0);
    CHECK_EQ_U64(test, result.exchanged, 0);
    CHECK_EQ_U64(test, done_arg.fail_reason, 4);
    CHECK_EQ_U64(test, done_arg.unk_reason, 0);
}

static void t_reviews_send_refusal_cancel_queued_fails_not_sent(ctest_t *test) {
    sources_send_wanted first;
    sources_send_wanted second;
    sources_send_ended ended;
    const reviews_send_item *second_item;
    CHECK(test, reviews_send_bench_open());
    reviews_send_bench_make_wanted(0xc1U, 21U, 10U, &first);
    CHECK(test, reviews_send_bench_send_wanted(&first));
    reviews_send_bench_make_wanted(0xc2U, 22U, 20U, &second);
    CHECK(test, reviews_send_bench_send_wanted(&second));
    second_item = reviews_send_find_reply(reviews_send_bench_book(), second.reply_id);
    CHECK(test, second_item != NULL);
    CHECK_EQ_U64(test, second_item->state, 1);
    CHECK(test, reviews_send_bench_send_cancel(second.reply_id, 1U));
    CHECK_EQ_U64(test, evtest_output_count(&reviews_send_bench_kit()->bench), 1);
    CHECK(test, reviews_send_request_ended(&ended));
    CHECK_EQ_U64(test, ended.outcome, 2);
    CHECK_EQ_U64(test, ended.reason, 4);
    CHECK_EQ_U64(test, reviews_send_pending_count(reviews_send_bench_book()), 1);
    CHECK(test, reviews_send_find_reply(reviews_send_bench_book(), second.reply_id) == NULL);
    CHECK_EQ_U64(test, reviews_send_find_reply(reviews_send_bench_book(), first.reply_id)->state, 2);
}

static void t_reviews_send_refusal_cancel_retry_wait_fails_not_sent(ctest_t *test) {
    sources_send_wanted wanted;
    const reviews_send_item *item;
    reviews_send_done_spec done_spec;
    sources_send_ended ended;
    CHECK(test, reviews_send_bench_open());
    reviews_send_bench_make_wanted(0xc3U, 23U, 10U, &wanted);
    CHECK(test, reviews_send_bench_send_wanted(&wanted));
    item = reviews_send_find_reply(reviews_send_bench_book(), wanted.reply_id);
    CHECK(test, item != NULL && reviews_send_bench_go_for(item));
    CHECK(test, reviews_send_bench_answer_inline(429U, "{\"error\":{\"code\":429}}", 60U, item->go_seq));
    memset(&done_spec, 0, sizeof done_spec);
    done_spec.call = item->call;
    done_spec.retry_s = 60U;
    done_spec.status = 429U;
    done_spec.outcome = OUTCALL_OUTCOME_LIMITED;
    CHECK(test, reviews_send_bench_done(&done_spec));
    CHECK_EQ_U64(test, item->state, 4);
    CHECK_EQ_U64(test, item->left_s, 60);
    CHECK(test, reviews_send_bench_send_cancel(wanted.reply_id, 1U));
    CHECK_EQ_U64(test, evtest_output_count(&reviews_send_bench_kit()->bench), 1);
    CHECK(test, reviews_send_request_ended(&ended));
    CHECK_EQ_U64(test, ended.outcome, 2);
    CHECK_EQ_U64(test, ended.reason, 4);
    CHECK_EQ_U64(test, reviews_send_pending_count(reviews_send_bench_book()), 0);
    CHECK(test, reviews_send_find_reply(reviews_send_bench_book(), wanted.reply_id) == NULL);
}

static void t_reviews_send_refusal_cancel_wanted_marks_cancelled(ctest_t *test) {
    uint8_t reply_id[16];
    const reviews_send_item *item = reviews_send_request_send(0xc4U, 24U, reply_id);
    CHECK(test, item != NULL);
    if (item == NULL) return;
    CHECK_EQ_U64(test, item->state, 2);
    CHECK(test, reviews_send_bench_send_cancel(reply_id, 1U));
    CHECK_EQ_U64(test, evtest_output_count(&reviews_send_bench_kit()->bench), 0);
    CHECK_EQ_U64(test, item->state, 5);
    CHECK_EQ_U64(test, reviews_send_pending_count(reviews_send_bench_book()), 1);
}

static void t_reviews_send_refusal_cancel_in_flight_ignored(ctest_t *test) {
    uint8_t reply_id[16];
    const reviews_send_item *item = reviews_send_request_in_flight(0xc5U, 25U, reply_id);
    CHECK(test, item != NULL);
    if (item == NULL) return;
    CHECK_EQ_U64(test, item->state, 3);
    CHECK(test, reviews_send_bench_send_cancel(reply_id, 1U));
    CHECK_EQ_U64(test, evtest_output_count(&reviews_send_bench_kit()->bench), 0);
    CHECK_EQ_U64(test, item->state, 3);
    CHECK_EQ_U64(test, reviews_send_pending_count(reviews_send_bench_book()), 1);
}

static void t_reviews_send_refusal_cancel_unknown_reply_ignored(ctest_t *test) {
    static const uint8_t absent_reply[16] = {0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55,
                                             0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55};
    CHECK(test, reviews_send_bench_open());
    CHECK(test, reviews_send_bench_send_cancel(absent_reply, 1U));
    CHECK_EQ_U64(test, evtest_output_count(&reviews_send_bench_kit()->bench), 0);
    CHECK_EQ_U64(test, reviews_send_pending_count(reviews_send_bench_book()), 0);
}

static void t_reviews_send_refusal_cancel_reserved_nonzero_refused_by_layout(ctest_t *test) {
    sources_send_cancel event;
    memset(&event, 0, sizeof event);
    memset(event.reply_id, 0x31, sizeof event.reply_id);
    event.reason = 1U;
    event.reserved[0] = 1U;
    CHECK(test, reviews_send_bench_open());
    CHECK(test, !reviews_send_request_cancel_step(&event, true));
    CHECK_EQ_U64(test, evtest_output_count(&reviews_send_bench_kit()->bench), 0);
    CHECK_EQ_U64(test, reviews_send_pending_count(reviews_send_bench_book()), 0);
}

static void t_reviews_send_refusal_go_wrong_service_ignored(ctest_t *test) {
    uint8_t reply_id[16];
    const reviews_send_item *item = reviews_send_request_send(0xd1U, 31U, reply_id);
    outcall_go go_event;
    CHECK(test, item != NULL);
    if (item == NULL) return;
    reviews_send_request_make_go(item, &go_event);
    go_event.service = 1U;
    CHECK(test, reviews_send_request_go_step(&go_event, false));
    CHECK_EQ_U64(test, evtest_output_count(&reviews_send_bench_kit()->bench), 0);
    CHECK_EQ_U64(test, item->state, 2);
    CHECK_EQ_U64(test, reviews_send_pending_count(reviews_send_bench_book()), 1);
}

static void t_reviews_send_refusal_go_wrong_operation_ignored(ctest_t *test) {
    uint8_t reply_id[16];
    const reviews_send_item *item = reviews_send_request_send(0xd2U, 32U, reply_id);
    outcall_go go_event;
    CHECK(test, item != NULL);
    if (item == NULL) return;
    reviews_send_request_make_go(item, &go_event);
    go_event.operation = 4U;
    CHECK(test, reviews_send_request_go_step(&go_event, false));
    CHECK_EQ_U64(test, evtest_output_count(&reviews_send_bench_kit()->bench), 0);
    CHECK_EQ_U64(test, item->state, 2);
    CHECK_EQ_U64(test, reviews_send_pending_count(reviews_send_bench_book()), 1);
    CHECK_EQ_U64(test, reviews_send_bench_count_kind(SOURCES_OUTCALL_REQUEST_BLOBS), 0);
    CHECK_EQ_U64(test, reviews_send_bench_count_kind(SOURCES_OUTCALL_RESULT), 0);
}

static void t_reviews_send_refusal_go_call_zero_refused(ctest_t *test) {
    uint8_t reply_id[16];
    const reviews_send_item *item = reviews_send_request_send(0xd3U, 33U, reply_id);
    outcall_go go_event;
    CHECK(test, item != NULL);
    if (item == NULL) return;
    reviews_send_request_make_go(item, &go_event);
    go_event.call = 0U;
    reviews_send_request_expect_refused(test, &go_event);
    CHECK_EQ_U64(test, item->state, 2);
}

static void t_reviews_send_refusal_go_unknown_call_refused(ctest_t *test) {
    uint8_t reply_id[16];
    const reviews_send_item *item = reviews_send_request_send(0xd4U, 34U, reply_id);
    outcall_go go_event;
    CHECK(test, item != NULL);
    if (item == NULL) return;
    reviews_send_request_make_go(item, &go_event);
    go_event.call = 999U;
    reviews_send_request_expect_refused(test, &go_event);
    CHECK_EQ_U64(test, item->state, 2);
}

static void t_reviews_send_refusal_go_arg_reserved_refused_keeps_wanted(ctest_t *test) {
    uint8_t reply_id[16];
    const reviews_send_item *item = reviews_send_request_send(0xd5U, 35U, reply_id);
    outcall_go go_event;
    reviews_send_arg arg;
    CHECK(test, item != NULL);
    if (item == NULL) return;
    reviews_send_request_make_go(item, &go_event);
    memcpy(&arg, go_event.arg, sizeof arg);
    arg.reserved[0] = 1U;
    memcpy(go_event.arg, &arg, sizeof arg);
    reviews_send_request_expect_refused(test, &go_event);
    CHECK_EQ_U64(test, item->state, 2);
    CHECK_EQ_U64(test, reviews_send_pending_count(reviews_send_bench_book()), 1);
}

static void t_reviews_send_refusal_go_send_seq_mismatch_refused_keeps_wanted(ctest_t *test) {
    uint8_t reply_id[16];
    const reviews_send_item *item = reviews_send_request_send(0xd6U, 36U, reply_id);
    outcall_go go_event;
    reviews_send_arg arg;
    CHECK(test, item != NULL);
    if (item == NULL) return;
    reviews_send_request_make_go(item, &go_event);
    memcpy(&arg, go_event.arg, sizeof arg);
    arg.send_seq += 1U;
    memcpy(go_event.arg, &arg, sizeof arg);
    reviews_send_request_expect_refused(test, &go_event);
    CHECK_EQ_U64(test, item->state, 2);
    CHECK_EQ_U64(test, reviews_send_pending_count(reviews_send_bench_book()), 1);
}

static void t_reviews_send_refusal_go_reply_id_mismatch_refused_keeps_wanted(ctest_t *test) {
    uint8_t reply_id[16];
    const reviews_send_item *item = reviews_send_request_send(0xd7U, 37U, reply_id);
    outcall_go go_event;
    reviews_send_arg arg;
    CHECK(test, item != NULL);
    if (item == NULL) return;
    reviews_send_request_make_go(item, &go_event);
    memcpy(&arg, go_event.arg, sizeof arg);
    arg.reply_id[0] ^= 0xFFU;
    memcpy(go_event.arg, &arg, sizeof arg);
    reviews_send_request_expect_refused(test, &go_event);
    CHECK_EQ_U64(test, item->state, 2);
    CHECK_EQ_U64(test, reviews_send_pending_count(reviews_send_bench_book()), 1);
}

static void t_reviews_send_refusal_go_second_go_in_flight_refused(ctest_t *test) {
    uint8_t reply_id[16];
    const reviews_send_item *item = reviews_send_request_send(0xd8U, 38U, reply_id);
    outcall_go go_event;
    CHECK(test, item != NULL);
    if (item == NULL) return;
    reviews_send_request_make_go(item, &go_event);
    CHECK(test, reviews_send_request_go_step(&go_event, false));
    CHECK_EQ_U64(test, item->state, 3);
    reviews_send_request_make_go(item, &go_event);
    reviews_send_request_expect_refused(test, &go_event);
    CHECK_EQ_U64(test, item->state, 3);
    CHECK_EQ_U64(test, reviews_send_bench_count_kind(SOURCES_OUTCALL_REQUEST_BLOBS), 0);
}

static bool reviews_send_request_budget_is(uint32_t expect_budget) {
    static reviews_send_req_parts parts;
    ev_head head;
    const unsigned char *payload = NULL;
    if (!reviews_send_bench_find_kind(SOURCES_OUTCALL_REQUEST_BLOBS, 0U, &head, &payload)) return false;
    if (!reviews_send_bench_unpack_req(payload, head.len, &parts)) return false;
    return parts.fixed.budget_ms == expect_budget;
}

static void t_reviews_send_refusal_go_budget_above_max_clamped(ctest_t *test) {
    uint8_t reply_id[16];
    const reviews_send_item *item = reviews_send_request_send(0xd9U, 39U, reply_id);
    outcall_go go_event;
    CHECK(test, item != NULL);
    if (item == NULL) return;
    reviews_send_request_make_go(item, &go_event);
    go_event.budget_ms = UINT32_MAX;
    CHECK(test, reviews_send_request_go_step(&go_event, true));
    CHECK_EQ_U64(test, evtest_output_count(&reviews_send_bench_kit()->bench), 1);
    CHECK_EQ_U64(test, reviews_send_bench_count_kind(SOURCES_OUTCALL_REQUEST_BLOBS), 1);
    CHECK_EQ_U64(test, reviews_send_bench_count_kind(SOURCES_OUTCALL_RESULT), 0);
    CHECK(test, reviews_send_request_budget_is(15000U));
    CHECK_EQ_U64(test, item->state, 3);
}

CTEST_SUITE("reviews_send_refusal_request",
            {"cancel_queued_fails_not_sent", t_reviews_send_refusal_cancel_queued_fails_not_sent},
            {"cancel_retry_wait_fails_not_sent", t_reviews_send_refusal_cancel_retry_wait_fails_not_sent},
            {"cancel_wanted_marks_cancelled", t_reviews_send_refusal_cancel_wanted_marks_cancelled},
            {"cancel_in_flight_ignored", t_reviews_send_refusal_cancel_in_flight_ignored},
            {"cancel_unknown_reply_ignored", t_reviews_send_refusal_cancel_unknown_reply_ignored},
            {"cancel_reserved_nonzero_refused_by_layout",
             t_reviews_send_refusal_cancel_reserved_nonzero_refused_by_layout},
            {"go_wrong_service_ignored", t_reviews_send_refusal_go_wrong_service_ignored},
            {"go_wrong_operation_ignored", t_reviews_send_refusal_go_wrong_operation_ignored},
            {"go_call_zero_refused", t_reviews_send_refusal_go_call_zero_refused},
            {"go_unknown_call_refused", t_reviews_send_refusal_go_unknown_call_refused},
            {"go_arg_reserved_refused_keeps_wanted",
             t_reviews_send_refusal_go_arg_reserved_refused_keeps_wanted},
            {"go_send_seq_mismatch_refused_keeps_wanted",
             t_reviews_send_refusal_go_send_seq_mismatch_refused_keeps_wanted},
            {"go_reply_id_mismatch_refused_keeps_wanted",
             t_reviews_send_refusal_go_reply_id_mismatch_refused_keeps_wanted},
            {"go_second_go_in_flight_refused", t_reviews_send_refusal_go_second_go_in_flight_refused},
            {"go_budget_above_max_clamped", t_reviews_send_refusal_go_budget_above_max_clamped})
