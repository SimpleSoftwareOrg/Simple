#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/sources/reviews_answer/reviews_answer.h"

typedef struct reviews_answer_test_record {
    uint16_t count;
    uint16_t no_text_count;
    uint32_t text_total;
    uint8_t last_has_recipient;
    uint8_t first_stars;
} reviews_answer_test_record;

static reviews_answer_work reviews_answer_test_work;
static reviews_answer_test_record reviews_answer_test_seen;

static void reviews_answer_test_sink(void *context, const reviews_answer_item *item) {
    reviews_answer_test_record *record = context;
    if (record->count == 0U) record->first_stars = item->stars;
    record->count += 1U;
    record->text_total += item->text_bytes;
    record->last_has_recipient = item->has_recipient;
    if (item->has_comment == 0U) record->no_text_count += 1U;
}

static void reviews_answer_test_reset(const char *body) {
    memset(&reviews_answer_test_work, 0, sizeof reviews_answer_test_work);
    memset(&reviews_answer_test_seen, 0, sizeof reviews_answer_test_seen);
    memcpy(reviews_answer_test_work.target_account, "100001", 6);
    memcpy(reviews_answer_test_work.target_location, "200002", 6);
    reviews_answer_test_work.target_account_bytes = 6;
    reviews_answer_test_work.target_location_bytes = 6;
    reviews_answer_test_work.has_target = 1;
    (void)reviews_answer_reader_open(&reviews_answer_test_work.reader, core_str_from_cstr(body));
}

static bool reviews_answer_test_begin_object(const char *body) {
    reviews_answer_test_reset(body);
    return reviews_answer_next_tok(&reviews_answer_test_work.reader) == JP_BEGIN_OBJ;
}

static bool reviews_answer_test_begin_array(const char *body) {
    reviews_answer_test_reset(body);
    return reviews_answer_next_tok(&reviews_answer_test_work.reader) == JP_BEGIN_ARR;
}

static void reviews_answer_test_parse_item_valid(ctest_t *test) {
    static const char body[] =
        "{\"reviewId\":\"rev-100\","
        "\"reviewer\":{\"displayName\":\"Fake Guest\",\"isAnonymous\":false},"
        "\"starRating\":\"FIVE\",\"comment\":\"Great sound\","
        "\"createTime\":\"2026-01-31T20:00:00Z\",\"updateTime\":\"2026-02-01T08:00:00Z\","
        "\"reviewReply\":{\"comment\":\"Thanks\"},"
        "\"name\":\"accounts/100001/locations/200002/reviews/rev-100\"}";
    reviews_answer_item *item = &reviews_answer_test_work.item;
    CHECK(test, reviews_answer_test_begin_object(body));
    CHECK_EQ_U64(test, reviews_answer_parse_item(&reviews_answer_test_work, core_str_from_cstr(body), item),
                 REVIEWS_ANSWER_ITEM_OK);
    CHECK_EQ_U64(test, item->stars, 5);
    CHECK_EQ_U64(test, item->has_reply, 1);
    CHECK_EQ_U64(test, item->has_recipient, 1);
    CHECK_EQ_U64(test, item->text_bytes, 11);
    CHECK_EQ_U64(test, item->text_raw_bytes, 13);
    CHECK_EQ_I64(test, item->created.utc, 1769889600);
    CHECK_EQ_I64(test, item->updated.utc, 1769932800);
    CHECK_EQ_U64(test, item->recipient_bytes, 7);
    CHECK_EQ_MEM(test, item->review_id, 7, "rev-100", 7);
}

static void reviews_answer_test_parse_item_no_text_and_bad(ctest_t *test) {
    static const char no_text[] =
        "{\"reviewId\":\"rev-notext\",\"starRating\":\"STAR_RATING_UNSPECIFIED\","
        "\"updateTime\":\"2026-02-01T08:00:00Z\","
        "\"name\":\"accounts/999999/locations/200002/reviews/rev-notext\"}";
    static const char bad_star[] =
        "{\"reviewId\":\"rev-bad\",\"starRating\":\"SIX\","
        "\"updateTime\":\"2026-02-01T08:00:00Z\"}";
    static const char missing_name[] =
        "{\"reviewId\":\"rev-bad\",\"starRating\":\"FIVE\","
        "\"updateTime\":\"2026-02-01T08:00:00Z\"}";
    reviews_answer_item *item = &reviews_answer_test_work.item;
    CHECK(test, reviews_answer_test_begin_object(no_text));
    CHECK_EQ_U64(test, reviews_answer_parse_item(&reviews_answer_test_work, core_str_from_cstr(no_text), item),
                 REVIEWS_ANSWER_ITEM_NO_TEXT);
    CHECK_EQ_U64(test, item->stars, 0);
    CHECK_EQ_U64(test, item->has_recipient, 0);
    CHECK(test, reviews_answer_test_begin_object(bad_star));
    CHECK_EQ_U64(test, reviews_answer_parse_item(&reviews_answer_test_work, core_str_from_cstr(bad_star), item),
                 REVIEWS_ANSWER_ITEM_BAD);
    CHECK(test, reviews_answer_test_begin_object(missing_name));
    CHECK_EQ_U64(test, reviews_answer_parse_item(&reviews_answer_test_work, core_str_from_cstr(missing_name),
                                                 item), REVIEWS_ANSWER_ITEM_BAD);
}

static const reviews_answer_sink_ops reviews_answer_test_sink_ops = {.sink = reviews_answer_test_sink};

static void reviews_answer_test_parse_reviews_array_cutoff(ctest_t *test) {
    static const char body[] =
        "[{\"reviewId\":\"a\",\"name\":\"accounts/100001/locations/200002/reviews/a\","
        "\"starRating\":\"FIVE\",\"updateTime\":\"2026-02-01T08:00:00Z\"},"
        "{\"reviewId\":\"b\",\"name\":\"accounts/100001/locations/200002/reviews/b\","
        "\"starRating\":\"FOUR\",\"updateTime\":\"2026-02-01T05:00:00Z\"}]";
    CHECK(test, reviews_answer_test_begin_array(body));
    reviews_answer_test_work.cutoff.utc = 1769922000;
    reviews_answer_test_work.sink = &reviews_answer_test_sink_ops;
    reviews_answer_test_work.sink_context = &reviews_answer_test_seen;
    CHECK(test, reviews_answer_parse_reviews_array(&reviews_answer_test_work, core_str_from_cstr(body)));
    CHECK_EQ_U64(test, reviews_answer_test_work.sum.reviews, 2);
    CHECK_EQ_U64(test, reviews_answer_test_work.sum.accepted, 1);
    CHECK_EQ_U64(test, reviews_answer_test_work.sum.dropped, 1);
    CHECK_EQ_U64(test, reviews_answer_test_work.sum.no_text, 1);
    CHECK_EQ_U64(test, reviews_answer_test_work.sum.hit_cutoff, 1);
    CHECK_EQ_U64(test, reviews_answer_test_seen.count, 1);
    CHECK_EQ_U64(test, reviews_answer_test_seen.first_stars, 5);
    CHECK_EQ_U64(test, reviews_answer_test_seen.last_has_recipient, 1);
}

static bool reviews_answer_test_many_body(char *room, size_t capacity, uint16_t count) {
    static const char item_text[] =
        "{\"reviewId\":\"rev-many\",\"name\":\"accounts/100001/locations/200002/reviews/rev-many\","
        "\"starRating\":\"FIVE\",\"updateTime\":\"2026-02-01T08:00:00Z\"}";
    size_t used = 0;
    if (capacity < 2U) return false;
    room[used] = '[';
    used += 1U;
    for (uint16_t index = 0; index < count; index++) {
        size_t length = sizeof item_text - 1U;
        if (index > 0U) {
            if (used + 1U >= capacity) return false;
            room[used] = ',';
            used += 1U;
        }
        if (used + length + 2U > capacity) return false;
        memcpy(room + used, item_text, length);
        used += length;
    }
    room[used] = ']';
    room[used + 1U] = '\0';
    return true;
}

static void reviews_answer_test_parse_reviews_array_page_limit(ctest_t *test) {
    static char body[10000];
    CHECK(test, reviews_answer_test_many_body(body, sizeof body, 50));
    CHECK(test, reviews_answer_test_begin_array(body));
    reviews_answer_test_work.sink = &reviews_answer_test_sink_ops;
    reviews_answer_test_work.sink_context = &reviews_answer_test_seen;
    CHECK(test, reviews_answer_parse_reviews_array(&reviews_answer_test_work, core_str_from_cstr(body)));
    CHECK_EQ_U64(test, reviews_answer_test_work.sum.accepted, 50);
    CHECK_EQ_U64(test, reviews_answer_test_seen.count, 50);
    CHECK(test, reviews_answer_test_many_body(body, sizeof body, 51));
    CHECK(test, reviews_answer_test_begin_array(body));
    reviews_answer_test_work.sink = &reviews_answer_test_sink_ops;
    reviews_answer_test_work.sink_context = &reviews_answer_test_seen;
    CHECK(test, !reviews_answer_parse_reviews_array(&reviews_answer_test_work, core_str_from_cstr(body)));
}

static void reviews_answer_test_parse_error_obj(ctest_t *test) {
    static const char body[] = "{\"code\":404,\"message\":\"not found\",\"status\":\"NOT_FOUND\"}";
    static const char bad[] = "{\"code\":999999}";
    CHECK(test, reviews_answer_test_begin_object(body));
    CHECK(test, reviews_answer_parse_error_obj(&reviews_answer_test_work));
    CHECK_EQ_U64(test, reviews_answer_test_work.sum.error_code, 404);
    CHECK(test, reviews_answer_test_begin_object(bad));
    CHECK(test, !reviews_answer_parse_error_obj(&reviews_answer_test_work));
}

static void reviews_answer_test_parse_root_scalar(ctest_t *test) {
    jpull_tok_t key = {.kind = JP_KEY, .text = core_str_from_cstr("averageRating")};
    jpull_tok_t total = {.kind = JP_KEY, .text = core_str_from_cstr("totalReviewCount")};
    jpull_tok_t token = {.kind = JP_KEY, .text = core_str_from_cstr("nextPageToken")};
    jpull_tok_t unknown = {.kind = JP_KEY, .text = core_str_from_cstr("ignored")};
    reviews_answer_test_reset("4.25");
    CHECK_EQ_I64(test, reviews_answer_next_tok(&reviews_answer_test_work.reader), JP_NUMBER);
    CHECK(test, reviews_answer_parse_root_scalar(&reviews_answer_test_work, &key, JP_NUMBER));
    CHECK_EQ_U64(test, reviews_answer_test_work.sum.average_milli, 4250);
    reviews_answer_test_reset("123");
    CHECK_EQ_I64(test, reviews_answer_next_tok(&reviews_answer_test_work.reader), JP_NUMBER);
    CHECK(test, reviews_answer_parse_root_scalar(&reviews_answer_test_work, &total, JP_NUMBER));
    CHECK_EQ_U64(test, reviews_answer_test_work.sum.total_count, 123);
    reviews_answer_test_reset("\"a/b=c\"");
    CHECK_EQ_I64(test, reviews_answer_next_tok(&reviews_answer_test_work.reader), JP_STRING);
    CHECK(test, reviews_answer_parse_root_scalar(&reviews_answer_test_work, &token, JP_STRING));
    CHECK_EQ_U64(test, reviews_answer_test_work.sum.token_bytes, 9);
    CHECK_EQ_MEM(test, reviews_answer_test_work.token_enc, 9, "a%2Fb%3Dc", 9);
    reviews_answer_test_reset("{\"x\":1}");
    CHECK_EQ_I64(test, reviews_answer_next_tok(&reviews_answer_test_work.reader), JP_BEGIN_OBJ);
    CHECK(test, reviews_answer_parse_root_scalar(&reviews_answer_test_work, &unknown, JP_BEGIN_OBJ));
    reviews_answer_test_reset("5.1");
    CHECK_EQ_I64(test, reviews_answer_next_tok(&reviews_answer_test_work.reader), JP_NUMBER);
    CHECK(test, !reviews_answer_parse_root_scalar(&reviews_answer_test_work, &key, JP_NUMBER));
}

static void reviews_answer_test_parse_handle_root_key(ctest_t *test) {
    jpull_tok_t reviews_key = {.kind = JP_KEY, .text = core_str_from_cstr("reviews")};
    jpull_tok_t error_key = {.kind = JP_KEY, .text = core_str_from_cstr("error")};
    jpull_tok_t total_key = {.kind = JP_KEY, .text = core_str_from_cstr("totalReviewCount")};
    reviews_answer_test_reset("[]");
    CHECK(test, reviews_answer_parse_handle_root_key(&reviews_answer_test_work, &reviews_key,
                                                     core_str_from_cstr("[]")));
    CHECK_EQ_U64(test, reviews_answer_test_work.sum.has_reviews, 1);
    reviews_answer_test_reset("{\"code\":401}");
    CHECK(test, reviews_answer_parse_handle_root_key(&reviews_answer_test_work, &error_key,
                                                     core_str_from_cstr("{\"code\":401}")));
    CHECK_EQ_U64(test, reviews_answer_test_work.sum.has_error, 1);
    CHECK_EQ_U64(test, reviews_answer_test_work.sum.error_code, 401);
    reviews_answer_test_reset("42");
    CHECK(test, reviews_answer_parse_handle_root_key(&reviews_answer_test_work, &total_key,
                                                     core_str_from_cstr("42")));
    CHECK_EQ_U64(test, reviews_answer_test_work.sum.total_count, 42);
}

static void reviews_answer_test_parse_envelope(ctest_t *test) {
    static const char body[] =
        "{\"reviews\":[{\"reviewId\":\"rev-100\","
        "\"name\":\"accounts/100001/locations/200002/reviews/rev-100\","
        "\"starRating\":\"FIVE\",\"comment\":\"ok\","
        "\"updateTime\":\"2026-02-01T08:00:00Z\"}],"
        "\"averageRating\":4.6,\"totalReviewCount\":123,\"nextPageToken\":\"tok+/1\"}";
    static const char bad[] = "{\"reviews\":[]} trailing";
    reviews_answer_test_reset(body);
    CHECK(test, reviews_answer_parse_envelope(&reviews_answer_test_work, core_str_from_cstr(body),
                                              &reviews_answer_test_sink_ops, &reviews_answer_test_seen));
    CHECK_EQ_U64(test, reviews_answer_test_work.sum.accepted, 1);
    CHECK_EQ_U64(test, reviews_answer_test_work.sum.reviews, 1);
    CHECK_EQ_U64(test, reviews_answer_test_work.sum.has_reviews, 1);
    CHECK_EQ_U64(test, reviews_answer_test_work.sum.average_milli, 4600);
    CHECK_EQ_U64(test, reviews_answer_test_work.sum.total_count, 123);
    CHECK_EQ_U64(test, reviews_answer_test_work.sum.token_bytes, 10);
    CHECK_EQ_MEM(test, reviews_answer_test_work.token_enc, 10, "tok%2B%2F1", 10);
    CHECK_EQ_U64(test, reviews_answer_test_seen.count, 1);
    CHECK(test, !reviews_answer_parse_envelope(&reviews_answer_test_work, core_str_from_cstr(bad),
                                               &reviews_answer_test_sink_ops, &reviews_answer_test_seen));
}

static void reviews_answer_test_parse_envelope_error_and_empty(ctest_t *test) {
    static const char error_body[] = "{\"error\":{\"code\":403,\"message\":\"denied\"}}";
    static const char empty_body[] = "{}";
    reviews_answer_test_reset(error_body);
    CHECK(test, reviews_answer_parse_envelope(&reviews_answer_test_work, core_str_from_cstr(error_body), NULL, NULL));
    CHECK_EQ_U64(test, reviews_answer_test_work.sum.has_error, 1);
    CHECK_EQ_U64(test, reviews_answer_test_work.sum.error_code, 403);
    reviews_answer_test_reset(empty_body);
    CHECK(test, reviews_answer_parse_envelope(&reviews_answer_test_work, core_str_from_cstr(empty_body), NULL, NULL));
    CHECK_EQ_U64(test, reviews_answer_test_work.sum.has_reviews, 0);
    CHECK_EQ_U64(test, reviews_answer_test_work.sum.accepted, 0);
    CHECK(test, !reviews_answer_parse_envelope(&reviews_answer_test_work, (core_str_t){NULL, 1}, NULL, NULL));
}

static void reviews_answer_test_parse_begin(ctest_t *test) {
    static const char body[] = "{\"reviews\":[]}";
    static const char array[] = "[]";
    memset(&reviews_answer_test_work, 0, sizeof reviews_answer_test_work);
    CHECK(test, reviews_answer_parse_begin(&reviews_answer_test_work, core_str_from_cstr(body)));
    CHECK_EQ_U64(test, reviews_answer_parse_step(&reviews_answer_test_work, core_str_from_cstr(body)), 2);
    CHECK_EQ_U64(test, reviews_answer_parse_step(&reviews_answer_test_work, core_str_from_cstr(body)), 2);
    CHECK(test, !reviews_answer_parse_begin(&reviews_answer_test_work, core_str_from_cstr(array)));
    CHECK_EQ_U64(test, reviews_answer_parse_step(&reviews_answer_test_work, core_str_from_cstr(body)), 0);
    CHECK(test, !reviews_answer_parse_begin(&reviews_answer_test_work, (core_str_t){NULL, 3}));
    memset(&reviews_answer_test_work, 0, sizeof reviews_answer_test_work);
    CHECK_EQ_U64(test, reviews_answer_parse_step(&reviews_answer_test_work, core_str_from_cstr(body)), 0);
}

static void reviews_answer_test_parse_step_items(ctest_t *test) {
    static const char body[] =
        "{\"reviews\":[{\"reviewId\":\"rev-100\","
        "\"name\":\"accounts/100001/locations/200002/reviews/rev-100\","
        "\"starRating\":\"FIVE\",\"comment\":\"ok\","
        "\"updateTime\":\"2026-02-01T08:00:00Z\"},"
        "{\"reviewId\":\"rev-101\","
        "\"name\":\"accounts/100001/locations/200002/reviews/rev-101\","
        "\"starRating\":\"FOUR\",\"comment\":\"fine\","
        "\"updateTime\":\"2026-02-01T07:00:00Z\"}],"
        "\"totalReviewCount\":2}";
    memset(&reviews_answer_test_work, 0, sizeof reviews_answer_test_work);
    reviews_answer_test_work.cutoff.utc = 1769929200;
    CHECK(test, reviews_answer_parse_begin(&reviews_answer_test_work, core_str_from_cstr(body)));
    CHECK_EQ_U64(test, reviews_answer_parse_step(&reviews_answer_test_work, core_str_from_cstr(body)), 1);
    CHECK_EQ_U64(test, reviews_answer_test_work.sum.accepted, 1);
    CHECK_EQ_U64(test, reviews_answer_test_work.sum.reviews, 1);
    CHECK_EQ_MEM(test, reviews_answer_test_work.item.review_id, 7, "rev-100", 7);
    CHECK_EQ_U64(test, reviews_answer_parse_step(&reviews_answer_test_work, core_str_from_cstr(body)), 2);
    CHECK_EQ_U64(test, reviews_answer_test_work.sum.reviews, 2);
    CHECK_EQ_U64(test, reviews_answer_test_work.sum.accepted, 1);
    CHECK_EQ_U64(test, reviews_answer_test_work.sum.dropped, 1);
    CHECK_EQ_U64(test, reviews_answer_test_work.sum.hit_cutoff, 1);
    CHECK_EQ_U64(test, reviews_answer_test_work.sum.total_count, 2);
}

static void reviews_answer_test_parse_step_error(ctest_t *test) {
    static const char bad_item[] = "{\"reviews\":[{\"reviewId\":\"rev-bad\"}]}";
    static const char trailing[] = "{\"reviews\":[]} trailing";
    static const char bad_error[] = "{\"error\":5}";
    memset(&reviews_answer_test_work, 0, sizeof reviews_answer_test_work);
    CHECK(test, reviews_answer_parse_begin(&reviews_answer_test_work, core_str_from_cstr(bad_item)));
    CHECK_EQ_U64(test, reviews_answer_parse_step(&reviews_answer_test_work, core_str_from_cstr(bad_item)), 0);
    CHECK_EQ_U64(test, reviews_answer_parse_step(&reviews_answer_test_work, core_str_from_cstr(bad_item)), 0);
    memset(&reviews_answer_test_work, 0, sizeof reviews_answer_test_work);
    CHECK(test, reviews_answer_parse_begin(&reviews_answer_test_work, core_str_from_cstr(trailing)));
    CHECK_EQ_U64(test, reviews_answer_parse_step(&reviews_answer_test_work, core_str_from_cstr(trailing)), 0);
    memset(&reviews_answer_test_work, 0, sizeof reviews_answer_test_work);
    CHECK(test, reviews_answer_parse_begin(&reviews_answer_test_work, core_str_from_cstr(bad_error)));
    CHECK_EQ_U64(test, reviews_answer_parse_step(&reviews_answer_test_work, core_str_from_cstr(bad_error)), 0);
}

CTEST_SUITE("reviews_answer_parse",
            {"parse_item_valid", reviews_answer_test_parse_item_valid},
            {"parse_item_no_text_and_bad", reviews_answer_test_parse_item_no_text_and_bad},
            {"parse_reviews_array_cutoff", reviews_answer_test_parse_reviews_array_cutoff},
            {"parse_reviews_array_page_limit", reviews_answer_test_parse_reviews_array_page_limit},
            {"parse_error_obj", reviews_answer_test_parse_error_obj},
            {"parse_root_scalar", reviews_answer_test_parse_root_scalar},
            {"parse_handle_root_key", reviews_answer_test_parse_handle_root_key},
            {"parse_envelope", reviews_answer_test_parse_envelope},
            {"parse_envelope_error_and_empty", reviews_answer_test_parse_envelope_error_and_empty},
            {"parse_begin", reviews_answer_test_parse_begin},
            {"parse_step_items", reviews_answer_test_parse_step_items},
            {"parse_step_error", reviews_answer_test_parse_step_error})
