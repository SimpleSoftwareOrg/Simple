#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"
#include "systems/inbox/sources/reviews_in/tests/reviews_in_bench.h"

static void check_new_review_fields(ctest_t *test, const sources_message_ready *ready,
                                    const sources_review_seen *seen, const sources_text_span *span) {
    uint8_t expect_thread[SOURCES_HASH_BYTES];
    uint8_t expect_sender[SOURCES_HASH_BYTES];
    reviews_in_rating_summary summary = reviews_in_summary(reviews_in_bench_poll());
    CHECK(test, reviews_in_thread_hash(core_str_from_cstr("rev-100"), expect_thread));
    CHECK(test, reviews_in_sender_hash(core_str_from_cstr("accounts/100001/locations/200002/reviews/rev-100"),
                                       expect_sender));
    CHECK_EQ_MEM(test, ready->thread_key_hash, 32, expect_thread, 32);
    CHECK_EQ_MEM(test, ready->sender_hash, 32, expect_sender, 32);
    CHECK_EQ_U64(test, ready->channel, 2);
    CHECK_EQ_U64(test, ready->text_bytes, 26);
    CHECK_EQ_U64(test, seen->stars, 5);
    CHECK_EQ_U64(test, seen->has_reply, 1);
    CHECK_EQ_I64(test, seen->created_utc, 1769889600);
    CHECK_EQ_I64(test, seen->updated_utc, 1769932800);
    CHECK_EQ_U64(test, span->in_blob, 1);
    CHECK_EQ_U64(test, summary.average_milli, 4600);
    CHECK_EQ_U64(test, summary.total_count, 123);
}

static void check_new_review_recipient(ctest_t *test) {
    static sources_recipient_blob recipient;
    static uint8_t expect_id[SOURCES_HASH_BYTES];
    static uint8_t expect_sender[SOURCES_HASH_BYTES];
    static uint8_t expect_thread[SOURCES_HASH_BYTES];
    ev_head head;
    const unsigned char *payload = NULL;
    CHECK_EQ_U64(test, reviews_in_bench_count_kind(SOURCES_RECIPIENT_BLOB_LONG), 1);
    CHECK(test, reviews_in_bench_find_kind(SOURCES_RECIPIENT_BLOB_LONG, 0, &head, &payload));
    memcpy(&recipient, payload, sizeof recipient);
    CHECK(test, sha256_of("rev-100", 7, expect_id));
    CHECK(test, reviews_in_sender_hash(core_str_from_cstr("accounts/100001/locations/200002/reviews/rev-100"),
                                       expect_sender));
    CHECK(test, reviews_in_thread_hash(core_str_from_cstr("rev-100"), expect_thread));
    CHECK_EQ_U64(test, recipient.blob_bytes, 7);
    CHECK_EQ_U64(test, recipient.channel, 2);
    CHECK_EQ_MEM(test, recipient.thread_key_hash, 32, expect_thread, 32);
    CHECK_EQ_MEM(test, recipient.recipient_mark_hash, 32, expect_sender, 32);
    CHECK_EQ_MEM(test, recipient.blob_hash, 32, expect_id, 32);
}

static void t_new_review_emits_ready_span_seen_and_summary(ctest_t *test) {
    static const char body[] =
        "{\"reviews\":[{\"reviewId\":\"rev-100\","
        "\"reviewer\":{\"displayName\":\"Fake Guest\",\"profilePhotoUrl\":\"https://img.example/a.png\","
        "\"isAnonymous\":false},\"starRating\":\"FIVE\",\"comment\":\"Great sound and warm staff\","
        "\"createTime\":\"2026-01-31T20:00:00Z\",\"updateTime\":\"2026-02-01T08:00:00Z\","
        "\"reviewReply\":{\"comment\":\"Thanks\",\"updateTime\":\"2026-02-01T08:30:00Z\"},"
        "\"name\":\"accounts/100001/locations/200002/reviews/rev-100\"}],"
        "\"averageRating\":4.6,\"totalReviewCount\":123}";
    sources_message_ready ready;
    sources_review_seen seen;
    sources_text_span span;
    ev_head head;
    const unsigned char *payload = NULL;
    CHECK(test, reviews_in_bench_open());
    CHECK(test, reviews_in_bench_set_target("100001", "200002"));
    CHECK(test, reviews_in_bench_set_mark(1769900000, 0));
    CHECK(test, reviews_in_bench_tick(BENCH_BASE_TIME_S));
    CHECK(test, reviews_in_bench_answer_blob(200, body, NULL));
    CHECK(test, reviews_in_bench_find_kind(SOURCES_MESSAGE_READY, 0, &head, &payload));
    memcpy(&ready, payload, sizeof ready);
    CHECK(test, reviews_in_bench_find_kind(SOURCES_REVIEW_SEEN, 0, &head, &payload));
    memcpy(&seen, payload, sizeof seen);
    CHECK(test, reviews_in_bench_find_kind(SOURCES_TEXT_SPAN, 0, &head, &payload));
    memcpy(&span, payload, sizeof span);
    check_new_review_fields(test, &ready, &seen, &span);
    check_new_review_recipient(test);
    CHECK(test, reviews_in_bench_refold());
}

static bool fetch_first_ready(const char *body, sources_message_ready *out_ready) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!reviews_in_bench_answer_blob(200, body, NULL)) return false;
    if (!reviews_in_bench_find_kind(SOURCES_MESSAGE_READY, 0, &head, &payload)) return false;
    memcpy(out_ready, payload, sizeof *out_ready);
    return true;
}

static void t_edited_review_shares_thread_with_new_ext_id(ctest_t *test) {
    static const char first_body[] =
        "{\"reviews\":[{\"reviewId\":\"rev-edit\","
        "\"name\":\"accounts/100001/locations/200002/reviews/rev-edit\","
        "\"starRating\":\"THREE\",\"comment\":\"initial\","
        "\"updateTime\":\"2026-02-01T07:00:00Z\"}]}";
    static const char edited_body[] =
        "{\"reviews\":[{\"reviewId\":\"rev-edit\","
        "\"name\":\"accounts/100001/locations/200002/reviews/rev-edit\","
        "\"starRating\":\"FIVE\",\"comment\":\"updated comment\","
        "\"updateTime\":\"2026-02-01T08:00:00Z\"}]}";
    sources_message_ready first_ready;
    sources_message_ready second_ready;
    CHECK(test, reviews_in_bench_open());
    CHECK(test, reviews_in_bench_set_mark(1769900000, 0));
    CHECK(test, reviews_in_bench_tick(BENCH_BASE_TIME_S));
    CHECK(test, fetch_first_ready(first_body, &first_ready));
    CHECK(test, reviews_in_bench_done(SOURCES_OP_LIST_REVIEWS, OUTCALL_OUTCOME_OK, 0));
    CHECK(test, reviews_in_bench_tick(BENCH_BASE_TIME_S + 3600));
    CHECK(test, fetch_first_ready(edited_body, &second_ready));
    CHECK_EQ_MEM(test, first_ready.thread_key_hash, 32, second_ready.thread_key_hash, 32);
    CHECK(test, memcmp(first_ready.ext_id_hash, second_ready.ext_id_hash, 32) != 0);
}

static void check_empty_review_outputs(ctest_t *test) {
    sources_message_ready ready;
    sources_review_seen seen;
    sources_text_span span;
    ev_head head;
    const unsigned char *payload = NULL;
    uint8_t empty_hash[SOURCES_HASH_BYTES];
    CHECK(test, sha256_of("", 0, empty_hash));
    CHECK_EQ_U64(test, reviews_in_bench_count_kind(SOURCES_MESSAGE_READY), 1);
    CHECK_EQ_U64(test, reviews_in_bench_count_kind(SOURCES_REVIEW_SEEN), 1);
    CHECK_EQ_U64(test, reviews_in_bench_count_kind(SOURCES_RECIPIENT_BLOB_LONG), 1);
    CHECK(test, reviews_in_bench_find_kind(SOURCES_MESSAGE_READY, 0, &head, &payload));
    memcpy(&ready, payload, sizeof ready);
    CHECK(test, reviews_in_bench_find_kind(SOURCES_REVIEW_SEEN, 0, &head, &payload));
    memcpy(&seen, payload, sizeof seen);
    CHECK(test, reviews_in_bench_find_kind(SOURCES_TEXT_SPAN, 0, &head, &payload));
    memcpy(&span, payload, sizeof span);
    CHECK_EQ_U64(test, ready.text_bytes, 0);
    CHECK_EQ_MEM(test, ready.text_hash, 32, empty_hash, 32);
    CHECK_EQ_U64(test, span.offset, 0);
    CHECK_EQ_U64(test, span.raw_bytes, 0);
    CHECK_EQ_U64(test, span.text_bytes, 0);
    CHECK_EQ_U64(test, seen.stars, 0);
    CHECK_EQ_U64(test, seen.has_reply, 0);
}

static void t_rating_without_text_emits_zero_byte_record(ctest_t *test) {
    static const char body[] =
        "{\"reviews\":[{\"reviewId\":\"rev-notext\","
        "\"name\":\"accounts/100001/locations/200002/reviews/rev-notext\","
        "\"starRating\":\"STAR_RATING_UNSPECIFIED\","
        "\"updateTime\":\"2026-02-01T08:00:00Z\"}]}";
    CHECK(test, reviews_in_bench_open());
    CHECK(test, reviews_in_bench_set_target("100001", "200002"));
    CHECK(test, reviews_in_bench_set_mark(1769900000, 0));
    CHECK(test, reviews_in_bench_tick(BENCH_BASE_TIME_S));
    CHECK(test, reviews_in_bench_answer_blob(200, body, NULL));
    check_empty_review_outputs(test);
    CHECK_EQ_U64(test, reviews_in_last_counts(reviews_in_bench_poll()).no_text, 1);
}

static void t_absent_reviews_array_is_valid_empty_poll(ctest_t *test) {
    static const char body[] = "{\"averageRating\":4.25,\"totalReviewCount\":42}";
    reviews_in_rating_summary summary;
    CHECK(test, reviews_in_bench_open());
    CHECK(test, reviews_in_bench_set_mark(1769900000, 0));
    CHECK(test, reviews_in_bench_tick(BENCH_BASE_TIME_S));
    CHECK(test, reviews_in_bench_answer_blob(200, body, NULL));
    CHECK_EQ_U64(test, reviews_in_bench_count_kind(SOURCES_MESSAGE_READY), 0);
    CHECK_EQ_U64(test, reviews_in_bench_count_kind(SOURCES_POLL_ENDED), 1);
    summary = reviews_in_summary(reviews_in_bench_poll());
    CHECK_EQ_U64(test, summary.average_milli, 4250);
    CHECK_EQ_U64(test, summary.total_count, 42);
}

static void parse_check_no_recipient(ctest_t *test, const char *body) {
    CHECK(test, reviews_in_bench_open());
    CHECK(test, reviews_in_bench_set_target("100001", "200002"));
    CHECK(test, reviews_in_bench_set_mark(1769900000, 0));
    CHECK(test, reviews_in_bench_tick(BENCH_BASE_TIME_S));
    CHECK(test, reviews_in_bench_answer_blob(200, body, NULL));
    CHECK_EQ_U64(test, reviews_in_bench_count_kind(SOURCES_MESSAGE_READY), 1);
    CHECK_EQ_U64(test, reviews_in_bench_count_kind(SOURCES_REVIEW_SEEN), 1);
    CHECK_EQ_U64(test, reviews_in_bench_count_kind(SOURCES_RECIPIENT_BLOB_LONG), 0);
}

static void t_review_name_other_account_gets_no_recipient_blob(ctest_t *test) {
    static const char body[] =
        "{\"reviews\":[{\"reviewId\":\"rev-other\","
        "\"name\":\"accounts/999999/locations/200002/reviews/rev-other\","
        "\"starRating\":\"FOUR\",\"comment\":\"other account review\","
        "\"updateTime\":\"2026-02-01T08:00:00Z\"}]}";
    parse_check_no_recipient(test, body);
}

static void t_review_id_bad_segment_gets_no_recipient_blob(ctest_t *test) {
    static const char slash_body[] =
        "{\"reviews\":[{\"reviewId\":\"rev/bad\","
        "\"name\":\"accounts/100001/locations/200002/reviews/rev/bad\","
        "\"starRating\":\"FOUR\",\"comment\":\"slash review\","
        "\"updateTime\":\"2026-02-01T08:00:00Z\"}]}";
    static const char percent_body[] =
        "{\"reviews\":[{\"reviewId\":\"rev%2Fbad\","
        "\"name\":\"accounts/100001/locations/200002/reviews/rev%2Fbad\","
        "\"starRating\":\"FOUR\",\"comment\":\"percent review\","
        "\"updateTime\":\"2026-02-01T08:00:00Z\"}]}";
    parse_check_no_recipient(test, slash_body);
    parse_check_no_recipient(test, percent_body);
}

static void parse_fill_long_id(char identifier[201]) {
    memset(identifier, 'b', 200U);
    identifier[200] = '\0';
}

static void parse_build_long_body(char *body, const char *identifier) {
    static const char prefix[] = "{\"reviews\":[{\"reviewId\":\"";
    static const char middle[] = "\",\"name\":\"accounts/100001/locations/200002/reviews/";
    static const char suffix[] = "\",\"starRating\":\"FOUR\",\"comment\":\"long review\","
                                 "\"updateTime\":\"2026-02-01T08:00:00Z\"}]}";
    size_t cursor = 0U;
    size_t id_len = strlen(identifier);
    size_t len = strlen(prefix);
    memcpy(body + cursor, prefix, len);
    cursor += len;
    memcpy(body + cursor, identifier, id_len);
    cursor += id_len;
    len = strlen(middle);
    memcpy(body + cursor, middle, len);
    cursor += len;
    memcpy(body + cursor, identifier, id_len);
    cursor += id_len;
    memcpy(body + cursor, suffix, strlen(suffix) + 1U);
}

static void t_review_id_200_bytes_gets_no_recipient_blob(ctest_t *test) {
    static char identifier[201];
    static char body[768];
    parse_fill_long_id(identifier);
    parse_build_long_body(body, identifier);
    parse_check_no_recipient(test, body);
}

CTEST_SUITE("reviews_in_parse",
            {"new_review_emits_ready_span_seen_and_summary", t_new_review_emits_ready_span_seen_and_summary},
            {"edited_review_shares_thread_with_new_ext_id", t_edited_review_shares_thread_with_new_ext_id},
            {"rating_without_text_emits_zero_byte_record", t_rating_without_text_emits_zero_byte_record},
            {"absent_reviews_array_is_valid_empty_poll", t_absent_reviews_array_is_valid_empty_poll},
            {"review_name_other_account_gets_no_recipient_blob",
             t_review_name_other_account_gets_no_recipient_blob},
            {"review_id_bad_segment_gets_no_recipient_blob",
             t_review_id_bad_segment_gets_no_recipient_blob},
            {"review_id_200_bytes_gets_no_recipient_blob",
             t_review_id_200_bytes_gets_no_recipient_blob})
