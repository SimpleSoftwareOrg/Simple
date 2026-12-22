#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/sources/reviews_send/tests/reviews_send_bench.h"

static bool reviews_send_wanted_ended(sources_send_ended *out_ended) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!reviews_send_bench_find_kind(SOURCES_SEND_ENDED, 0U, &head, &payload)) return false;
    if (head.len < sizeof *out_ended) return false;
    memcpy(out_ended, payload, sizeof *out_ended);
    return true;
}

static void reviews_send_wanted_expect(ctest_t *test, const sources_send_wanted *event,
                                       uint8_t expect_reason) {
    sources_send_ended ended;
    CHECK(test, reviews_send_bench_open());
    CHECK(test, reviews_send_bench_send_wanted(event));
    CHECK_EQ_U64(test, evtest_output_count(&reviews_send_bench_kit()->bench), 1);
    CHECK_EQ_U64(test, reviews_send_bench_count_kind(SOURCES_SEND_ENDED), 1);
    CHECK_EQ_U64(test, reviews_send_bench_count_kind(SOURCES_OUTCALL_WANT), 0);
    CHECK_EQ_U64(test, reviews_send_bench_count_kind(SOURCES_OUTCALL_REQUEST_BLOBS), 0);
    CHECK_EQ_U64(test, reviews_send_bench_count_kind(SOURCES_OUTCALL_RESULT), 0);
    CHECK(test, reviews_send_wanted_ended(&ended));
    CHECK_EQ_U64(test, ended.outcome, 2);
    CHECK_EQ_U64(test, ended.reason, expect_reason);
    CHECK_EQ_U64(test, reviews_send_pending_count(reviews_send_bench_book()), 0);
    CHECK(test, reviews_send_find_reply(reviews_send_bench_book(), event->reply_id) == NULL);
}

static void t_reviews_send_refusal_wanted_send_seq_zero(ctest_t *test) {
    sources_send_wanted wanted;
    reviews_send_bench_make_wanted(0xa1U, 1U, 10U, &wanted);
    wanted.send_seq = 0U;
    reviews_send_wanted_expect(test, &wanted, 4U);
}

static void t_reviews_send_refusal_wanted_text_zero(ctest_t *test) {
    sources_send_wanted wanted;
    reviews_send_bench_make_wanted(0xa2U, 2U, 10U, &wanted);
    wanted.text_bytes = 0U;
    reviews_send_wanted_expect(test, &wanted, 4U);
}

static void t_reviews_send_refusal_wanted_recipient_zero(ctest_t *test) {
    sources_send_wanted wanted;
    reviews_send_bench_make_wanted(0xa3U, 3U, 10U, &wanted);
    wanted.recipient_blob_bytes = 0U;
    reviews_send_wanted_expect(test, &wanted, 4U);
}

static void t_reviews_send_refusal_wanted_reply_id_zero(ctest_t *test) {
    sources_send_wanted wanted;
    reviews_send_bench_make_wanted(0xa4U, 4U, 10U, &wanted);
    memset(wanted.reply_id, 0, sizeof wanted.reply_id);
    reviews_send_wanted_expect(test, &wanted, 4U);
}

static void t_reviews_send_refusal_wanted_recipient_hash_zero(ctest_t *test) {
    sources_send_wanted wanted;
    reviews_send_bench_make_wanted(0xa5U, 5U, 10U, &wanted);
    memset(wanted.recipient_blob_hash, 0, sizeof wanted.recipient_blob_hash);
    reviews_send_wanted_expect(test, &wanted, 4U);
}

static void t_reviews_send_refusal_wanted_text_hash_zero(ctest_t *test) {
    sources_send_wanted wanted;
    reviews_send_bench_make_wanted(0xa6U, 6U, 10U, &wanted);
    memset(wanted.text_hash, 0, sizeof wanted.text_hash);
    reviews_send_wanted_expect(test, &wanted, 4U);
}

static void t_reviews_send_refusal_wanted_reserved_nonzero_refused_by_layout(ctest_t *test) {
    sources_send_wanted wanted;
    reviews_send_bench_make_wanted(0xa7U, 7U, 10U, &wanted);
    wanted.reserved[0] = 1U;
    CHECK(test, reviews_send_bench_open());
    CHECK(test, !reviews_send_bench_send_wanted(&wanted));
    CHECK_EQ_U64(test, evtest_output_count(&reviews_send_bench_kit()->bench), 0);
    CHECK_EQ_U64(test, reviews_send_pending_count(reviews_send_bench_book()), 0);
    CHECK(test, reviews_send_find_reply(reviews_send_bench_book(), wanted.reply_id) == NULL);
}

static void t_reviews_send_refusal_wanted_wrong_channel_ignored(ctest_t *test) {
    sources_send_wanted wanted;
    reviews_send_bench_make_wanted(0xa8U, 8U, 10U, &wanted);
    wanted.channel = SOURCES_CHANNEL_TELEGRAM;
    CHECK(test, reviews_send_bench_open());
    CHECK(test, reviews_send_bench_send_wanted(&wanted));
    CHECK_EQ_U64(test, evtest_output_count(&reviews_send_bench_kit()->bench), 0);
    CHECK_EQ_U64(test, reviews_send_bench_count_kind(SOURCES_SEND_ENDED), 0);
    CHECK_EQ_U64(test, reviews_send_pending_count(reviews_send_bench_book()), 0);
    CHECK(test, reviews_send_find_reply(reviews_send_bench_book(), wanted.reply_id) == NULL);
}

static void t_reviews_send_refusal_wanted_duplicate_reply_id_ignored(ctest_t *test) {
    sources_send_wanted first;
    sources_send_wanted second;
    const reviews_send_item *item;
    CHECK(test, reviews_send_bench_open());
    reviews_send_bench_make_wanted(0xb1U, 11U, 10U, &first);
    CHECK(test, reviews_send_bench_send_wanted(&first));
    item = reviews_send_find_reply(reviews_send_bench_book(), first.reply_id);
    CHECK(test, item != NULL);
    CHECK_EQ_U64(test, item->state, 2);
    reviews_send_bench_make_wanted(0xb2U, 12U, 20U, &second);
    memcpy(second.reply_id, first.reply_id, sizeof second.reply_id);
    CHECK(test, reviews_send_bench_send_wanted(&second));
    CHECK_EQ_U64(test, evtest_output_count(&reviews_send_bench_kit()->bench), 0);
    CHECK_EQ_U64(test, reviews_send_pending_count(reviews_send_bench_book()), 1);
    CHECK_EQ_U64(test, item->state, 2);
    CHECK_EQ_U64(test, item->send_seq, 11);
}

static void t_reviews_send_refusal_wanted_while_active_queued_without_output(ctest_t *test) {
    sources_send_wanted first;
    sources_send_wanted second;
    const reviews_send_item *first_item;
    const reviews_send_item *second_item;
    CHECK(test, reviews_send_bench_open());
    reviews_send_bench_make_wanted(0xb3U, 13U, 10U, &first);
    CHECK(test, reviews_send_bench_send_wanted(&first));
    reviews_send_bench_make_wanted(0xb4U, 14U, 20U, &second);
    CHECK(test, reviews_send_bench_send_wanted(&second));
    CHECK_EQ_U64(test, evtest_output_count(&reviews_send_bench_kit()->bench), 0);
    CHECK_EQ_U64(test, reviews_send_pending_count(reviews_send_bench_book()), 2);
    first_item = reviews_send_find_reply(reviews_send_bench_book(), first.reply_id);
    second_item = reviews_send_find_reply(reviews_send_bench_book(), second.reply_id);
    CHECK(test, first_item != NULL && second_item != NULL);
    CHECK_EQ_U64(test, first_item->state, 2);
    CHECK_EQ_U64(test, second_item->state, 1);
}

static void t_reviews_send_refusal_wanted_recipient_128_accepted(ctest_t *test) {
    sources_send_wanted wanted;
    const reviews_send_item *item;
    CHECK(test, reviews_send_bench_open());
    reviews_send_bench_make_wanted(0xb5U, 15U, 10U, &wanted);
    wanted.recipient_blob_bytes = 128U;
    CHECK(test, reviews_send_bench_send_wanted(&wanted));
    CHECK_EQ_U64(test, reviews_send_bench_count_kind(SOURCES_SEND_ENDED), 0);
    CHECK_EQ_U64(test, reviews_send_bench_count_kind(SOURCES_OUTCALL_WANT), 1);
    CHECK_EQ_U64(test, reviews_send_pending_count(reviews_send_bench_book()), 1);
    item = reviews_send_find_reply(reviews_send_bench_book(), wanted.reply_id);
    CHECK(test, item != NULL);
    CHECK_EQ_U64(test, item->recipient_blob_bytes, 128);
}

CTEST_SUITE("reviews_send_refusal_wanted",
            {"send_seq_zero", t_reviews_send_refusal_wanted_send_seq_zero},
            {"text_zero", t_reviews_send_refusal_wanted_text_zero},
            {"recipient_zero", t_reviews_send_refusal_wanted_recipient_zero},
            {"reply_id_zero", t_reviews_send_refusal_wanted_reply_id_zero},
            {"recipient_hash_zero", t_reviews_send_refusal_wanted_recipient_hash_zero},
            {"text_hash_zero", t_reviews_send_refusal_wanted_text_hash_zero},
            {"reserved_nonzero_refused_by_layout",
             t_reviews_send_refusal_wanted_reserved_nonzero_refused_by_layout},
            {"wrong_channel_ignored", t_reviews_send_refusal_wanted_wrong_channel_ignored},
            {"duplicate_reply_id_ignored", t_reviews_send_refusal_wanted_duplicate_reply_id_ignored},
            {"while_active_queued_without_output",
             t_reviews_send_refusal_wanted_while_active_queued_without_output},
            {"recipient_128_accepted", t_reviews_send_refusal_wanted_recipient_128_accepted})
