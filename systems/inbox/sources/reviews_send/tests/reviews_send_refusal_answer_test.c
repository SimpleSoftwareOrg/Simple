#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/sources/reviews_send/tests/reviews_send_bench.h"

typedef struct reviews_send_answer_expect {
    uint8_t result_outcome;
    uint8_t fail_reason;
    uint8_t unk_reason;
    uint8_t result_exchanged;
    uint8_t asks_for_key;
} reviews_send_answer_expect;

static bool reviews_send_answer_result(outcall_result *out_result) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!reviews_send_bench_find_kind(SOURCES_OUTCALL_RESULT, 0U, &head, &payload)) return false;
    if (head.len < sizeof *out_result) return false;
    memcpy(out_result, payload, sizeof *out_result);
    return true;
}

static const reviews_send_item *reviews_send_answer_open_item(void) {
    sources_send_wanted wanted;
    const reviews_send_item *item;
    if (!reviews_send_bench_open()) return NULL;
    reviews_send_bench_make_wanted(0x92U, 1U, 10U, &wanted);
    if (!reviews_send_bench_send_wanted(&wanted)) return NULL;
    item = reviews_send_find_reply(reviews_send_bench_book(), wanted.reply_id);
    if (item == NULL || !reviews_send_bench_go_for(item)) return NULL;
    return reviews_send_find_reply(reviews_send_bench_book(), wanted.reply_id);
}

static void reviews_send_answer_result_and_wants(ctest_t *test, uint32_t wants) {
    CHECK_EQ_U64(test, evtest_output_count(&reviews_send_bench_kit()->bench), 1U + wants);
    CHECK_EQ_U64(test, reviews_send_bench_count_kind(SOURCES_OUTCALL_WANT), wants);
    CHECK_EQ_U64(test, reviews_send_bench_count_kind(SOURCES_OUTCALL_RESULT), 1);
    CHECK_EQ_U64(test, reviews_send_bench_count_kind(SOURCES_SEND_ENDED), 0);
    CHECK_EQ_U64(test, reviews_send_bench_count_kind(SOURCES_OUTCALL_REQUEST_BLOBS), 0);
}

static void reviews_send_answer_only_result(ctest_t *test) { reviews_send_answer_result_and_wants(test, 0U); }

static bool reviews_send_answer_step_raw(const outcall_answered_blobs *event, uint32_t len, bool stored) {
    evtest_event wrapped = {.kind = SOURCES_OUTCALL_ANSWERED_BLOBS, .len = len, .payload = event,
                            .time_us = (int64_t)REVIEWS_SEND_BENCH_BASE_S * 1000000LL, .stored = stored};
    return evtest_kit_step(reviews_send_bench_kit(), &wrapped) == EVTEST_OK;
}

static void reviews_send_answer_check_driver(ctest_t *test, uint8_t driver_outcome, uint8_t exchanged,
                                              const reviews_send_answer_expect *expect) {
    reviews_send_answer_spec spec = {0};
    const reviews_send_item *item = reviews_send_answer_open_item();
    outcall_result result;
    reviews_send_done_arg done_arg;
    CHECK(test, item != NULL);
    if (item == NULL) return;
    spec.driver_outcome = driver_outcome;
    spec.exchanged = exchanged;
    CHECK(test, reviews_send_bench_answer(&spec, item->go_seq));
    reviews_send_answer_result_and_wants(test, expect->asks_for_key);
    CHECK(test, reviews_send_answer_result(&result));
    memcpy(&done_arg, result.done_arg, sizeof done_arg);
    CHECK_EQ_U64(test, result.outcome, expect->result_outcome);
    CHECK_EQ_U64(test, result.exchanged, expect->result_exchanged);
    CHECK_EQ_U64(test, result.http_status, 0);
    CHECK_EQ_U64(test, done_arg.fail_reason, expect->fail_reason);
    CHECK_EQ_U64(test, done_arg.unk_reason, expect->unk_reason);
    CHECK_EQ_U64(test, item->state, expect->asks_for_key != 0U ? 2 : 3);
    CHECK_EQ_U64(test, reviews_send_pending_count(reviews_send_bench_book()), 1);
}

static void t_reviews_send_refusal_answer_driver_unreachable_before_send(ctest_t *test) {
    reviews_send_answer_expect expect = {.result_outcome = 2, .fail_reason = 2, .unk_reason = 0,
                                         .result_exchanged = 0};
    reviews_send_answer_check_driver(test, 1U, 0U, &expect);
}

static void t_reviews_send_refusal_answer_driver_unreachable_after_send(ctest_t *test) {
    reviews_send_answer_expect expect = {.result_outcome = 2, .fail_reason = 0, .unk_reason = 4,
                                         .result_exchanged = 1};
    reviews_send_answer_check_driver(test, 1U, 1U, &expect);
}

static void t_reviews_send_refusal_answer_driver_tls_before_send(ctest_t *test) {
    reviews_send_answer_expect expect = {.result_outcome = 2, .fail_reason = 2, .unk_reason = 0,
                                         .result_exchanged = 0};
    reviews_send_answer_check_driver(test, 2U, 0U, &expect);
}

static void t_reviews_send_refusal_answer_driver_tls_after_send(ctest_t *test) {
    reviews_send_answer_expect expect = {.result_outcome = 2, .fail_reason = 0, .unk_reason = 4,
                                         .result_exchanged = 1};
    reviews_send_answer_check_driver(test, 2U, 1U, &expect);
}

static void t_reviews_send_refusal_answer_driver_timeout_before_send(ctest_t *test) {
    reviews_send_answer_expect expect = {.result_outcome = 3, .fail_reason = 4, .unk_reason = 0,
                                         .result_exchanged = 0};
    reviews_send_answer_check_driver(test, 3U, 0U, &expect);
}

static void t_reviews_send_refusal_answer_driver_timeout_after_send(ctest_t *test) {
    reviews_send_answer_expect expect = {.result_outcome = 3, .fail_reason = 0, .unk_reason = 3,
                                         .result_exchanged = 1};
    reviews_send_answer_check_driver(test, 3U, 1U, &expect);
}

static void t_reviews_send_refusal_answer_driver_no_secret_not_configured(ctest_t *test) {
    reviews_send_answer_expect expect = {.result_outcome = 8, .fail_reason = 3, .unk_reason = 0,
                                         .result_exchanged = 0, .asks_for_key = 1U};
    reviews_send_answer_check_driver(test, 6U, 1U, &expect);
}

static void t_reviews_send_refusal_answer_driver_bad_blob_refused(ctest_t *test) {
    reviews_send_answer_expect expect = {.result_outcome = 1, .fail_reason = 4, .unk_reason = 0,
                                         .result_exchanged = 0};
    reviews_send_answer_check_driver(test, 10U, 1U, &expect);
}

static void t_reviews_send_refusal_answer_driver_busy_refused(ctest_t *test) {
    reviews_send_answer_expect expect = {.result_outcome = 1, .fail_reason = 4, .unk_reason = 0,
                                         .result_exchanged = 0};
    reviews_send_answer_check_driver(test, 7U, 1U, &expect);
}

static void t_reviews_send_refusal_answer_driver_again_unknown(ctest_t *test) {
    reviews_send_answer_expect expect = {.result_outcome = 9, .fail_reason = 0, .unk_reason = 1,
                                         .result_exchanged = 1};
    reviews_send_answer_check_driver(test, 9U, 1U, &expect);
}

static void t_reviews_send_refusal_answer_driver_too_large_unknown(ctest_t *test) {
    reviews_send_answer_expect expect = {.result_outcome = 5, .fail_reason = 0, .unk_reason = 4,
                                         .result_exchanged = 1};
    reviews_send_answer_check_driver(test, 4U, 1U, &expect);
}

static void t_reviews_send_refusal_answer_driver_no_room_unknown(ctest_t *test) {
    reviews_send_answer_expect expect = {.result_outcome = 5, .fail_reason = 0, .unk_reason = 4,
                                         .result_exchanged = 1};
    reviews_send_answer_check_driver(test, 8U, 1U, &expect);
}

static void t_reviews_send_refusal_answer_driver_bad_answer_unknown(ctest_t *test) {
    reviews_send_answer_expect expect = {.result_outcome = 4, .fail_reason = 0, .unk_reason = 4,
                                         .result_exchanged = 1};
    reviews_send_answer_check_driver(test, 5U, 1U, &expect);
}

static void t_reviews_send_refusal_answer_without_active_go_ignored(ctest_t *test) {
    CHECK(test, reviews_send_bench_open());
    CHECK(test, reviews_send_bench_answer_inline(200U, "{}", 0U, 0U));
    CHECK_EQ_U64(test, evtest_output_count(&reviews_send_bench_kit()->bench), 0);
    CHECK_EQ_U64(test, reviews_send_pending_count(reviews_send_bench_book()), 0);
}

static void t_reviews_send_refusal_answer_before_go_ignored(ctest_t *test) {
    sources_send_wanted wanted;
    const reviews_send_item *item;
    CHECK(test, reviews_send_bench_open());
    reviews_send_bench_make_wanted(0x93U, 1U, 10U, &wanted);
    CHECK(test, reviews_send_bench_send_wanted(&wanted));
    item = reviews_send_find_reply(reviews_send_bench_book(), wanted.reply_id);
    CHECK(test, item != NULL);
    CHECK_EQ_U64(test, item->state, 2);
    CHECK(test, reviews_send_bench_answer_inline(200U, "{}", 0U, 1U));
    CHECK_EQ_U64(test, evtest_output_count(&reviews_send_bench_kit()->bench), 0);
    CHECK_EQ_U64(test, reviews_send_pending_count(reviews_send_bench_book()), 1);
}

static void t_reviews_send_refusal_answer_stale_go_seq_ignored(ctest_t *test) {
    const reviews_send_item *item = reviews_send_answer_open_item();
    CHECK(test, item != NULL);
    if (item == NULL) return;
    CHECK(test, reviews_send_bench_answer_inline(200U, "{}", 0U, item->go_seq + 1U));
    CHECK_EQ_U64(test, evtest_output_count(&reviews_send_bench_kit()->bench), 0);
    CHECK_EQ_U64(test, item->state, 3);
    CHECK_EQ_U64(test, reviews_send_pending_count(reviews_send_bench_book()), 1);
}

static void t_reviews_send_refusal_answer_missing_blob_is_bad_answer(ctest_t *test) {
    const reviews_send_item *item = reviews_send_answer_open_item();
    reviews_send_answer_spec spec = {0};
    outcall_result result;
    reviews_send_done_arg done_arg;
    CHECK(test, item != NULL);
    if (item == NULL) return;
    spec.status = 200U;
    spec.in_blob = 1U;
    spec.exchanged = 1U;
    memset(spec.blob_hash, 0xAB, sizeof spec.blob_hash);
    CHECK(test, reviews_send_bench_answer(&spec, item->go_seq));
    reviews_send_answer_only_result(test);
    CHECK(test, reviews_send_answer_result(&result));
    memcpy(&done_arg, result.done_arg, sizeof done_arg);
    CHECK_EQ_U64(test, result.outcome, 4);
    CHECK_EQ_U64(test, result.http_status, 200);
    CHECK_EQ_U64(test, result.exchanged, 1);
    CHECK_EQ_U64(test, done_arg.fail_reason, 0);
    CHECK_EQ_U64(test, done_arg.unk_reason, 4);
    CHECK_EQ_U64(test, item->state, 3);
    CHECK_EQ_U64(test, reviews_send_pending_count(reviews_send_bench_book()), 1);
}

static void t_reviews_send_refusal_answer_status_600_clamped_to_zero(ctest_t *test) {
    const reviews_send_item *item = reviews_send_answer_open_item();
    outcall_answered_blobs event;
    outcall_result result;
    reviews_send_done_arg done_arg;
    CHECK(test, item != NULL);
    if (item == NULL) return;
    memset(&event, 0, sizeof event);
    event.go_seq = item->go_seq;
    event.status = 600U;
    event.outcome = 0U;
    event.exchanged = 1U;
    CHECK(test, reviews_send_answer_step_raw(&event, sizeof event, true));
    reviews_send_answer_only_result(test);
    CHECK(test, reviews_send_answer_result(&result));
    memcpy(&done_arg, result.done_arg, sizeof done_arg);
    CHECK_EQ_U64(test, result.outcome, 1);
    CHECK_EQ_U64(test, result.http_status, 0);
    CHECK_EQ_U64(test, result.exchanged, 1);
    CHECK_EQ_U64(test, done_arg.fail_reason, 1);
    CHECK_EQ_U64(test, done_arg.unk_reason, 0);
    CHECK_EQ_U64(test, item->state, 3);
}

static void t_reviews_send_refusal_answer_driver_11_stored_bad_answer(ctest_t *test) {
    const reviews_send_item *item = reviews_send_answer_open_item();
    outcall_answered_blobs event;
    outcall_result result;
    reviews_send_done_arg done_arg;
    CHECK(test, item != NULL);
    if (item == NULL) return;
    memset(&event, 0, sizeof event);
    event.go_seq = item->go_seq;
    event.status = 200U;
    event.outcome = 11U;
    event.exchanged = 1U;
    CHECK(test, reviews_send_answer_step_raw(&event, sizeof event, true));
    reviews_send_answer_only_result(test);
    CHECK(test, reviews_send_answer_result(&result));
    memcpy(&done_arg, result.done_arg, sizeof done_arg);
    CHECK_EQ_U64(test, result.outcome, 4);
    CHECK_EQ_U64(test, result.http_status, 200);
    CHECK_EQ_U64(test, result.exchanged, 1);
    CHECK_EQ_U64(test, done_arg.fail_reason, 0);
    CHECK_EQ_U64(test, done_arg.unk_reason, 4);
    CHECK_EQ_U64(test, item->state, 3);
}

static void t_reviews_send_refusal_answer_body_longer_than_tail_refused_by_layout(ctest_t *test) {
    outcall_answered_blobs event;
    memset(&event, 0, sizeof event);
    event.status = 200U;
    event.outcome = 0U;
    event.exchanged = 1U;
    event.body_bytes = 1U;
    CHECK(test, reviews_send_bench_open());
    CHECK(test, !reviews_send_answer_step_raw(&event, sizeof event, true));
    CHECK_EQ_U64(test, evtest_output_count(&reviews_send_bench_kit()->bench), 0);
    CHECK_EQ_U64(test, reviews_send_pending_count(reviews_send_bench_book()), 0);
}

static void t_reviews_send_refusal_answer_plain_bytes_exceed_tail_refused_by_layout(ctest_t *test) {
    outcall_answered_blobs event;
    memset(&event, 0, sizeof event);
    event.status = 200U;
    event.outcome = 0U;
    event.exchanged = 1U;
    event.plain_bytes_1 = 1U;
    CHECK(test, reviews_send_bench_open());
    CHECK(test, !reviews_send_answer_step_raw(&event, sizeof event, true));
    CHECK_EQ_U64(test, evtest_output_count(&reviews_send_bench_kit()->bench), 0);
    CHECK_EQ_U64(test, reviews_send_pending_count(reviews_send_bench_book()), 0);
}

CTEST_SUITE("reviews_send_refusal_answer",
            {"driver_unreachable_before_send", t_reviews_send_refusal_answer_driver_unreachable_before_send},
            {"driver_unreachable_after_send", t_reviews_send_refusal_answer_driver_unreachable_after_send},
            {"driver_tls_before_send", t_reviews_send_refusal_answer_driver_tls_before_send},
            {"driver_tls_after_send", t_reviews_send_refusal_answer_driver_tls_after_send},
            {"driver_timeout_before_send", t_reviews_send_refusal_answer_driver_timeout_before_send},
            {"driver_timeout_after_send", t_reviews_send_refusal_answer_driver_timeout_after_send},
            {"driver_no_secret_not_configured", t_reviews_send_refusal_answer_driver_no_secret_not_configured},
            {"driver_bad_blob_refused", t_reviews_send_refusal_answer_driver_bad_blob_refused},
            {"driver_busy_refused", t_reviews_send_refusal_answer_driver_busy_refused},
            {"driver_again_unknown", t_reviews_send_refusal_answer_driver_again_unknown},
            {"driver_too_large_unknown", t_reviews_send_refusal_answer_driver_too_large_unknown},
            {"driver_no_room_unknown", t_reviews_send_refusal_answer_driver_no_room_unknown},
            {"driver_bad_answer_unknown", t_reviews_send_refusal_answer_driver_bad_answer_unknown},
            {"without_active_go_ignored", t_reviews_send_refusal_answer_without_active_go_ignored},
            {"before_go_ignored", t_reviews_send_refusal_answer_before_go_ignored},
            {"stale_go_seq_ignored", t_reviews_send_refusal_answer_stale_go_seq_ignored},
            {"missing_blob_is_bad_answer", t_reviews_send_refusal_answer_missing_blob_is_bad_answer},
            {"status_600_clamped_to_zero", t_reviews_send_refusal_answer_status_600_clamped_to_zero},
            {"driver_11_stored_bad_answer", t_reviews_send_refusal_answer_driver_11_stored_bad_answer},
            {"body_longer_than_tail_refused_by_layout",
             t_reviews_send_refusal_answer_body_longer_than_tail_refused_by_layout},
            {"plain_bytes_exceed_tail_refused_by_layout",
             t_reviews_send_refusal_answer_plain_bytes_exceed_tail_refused_by_layout})
