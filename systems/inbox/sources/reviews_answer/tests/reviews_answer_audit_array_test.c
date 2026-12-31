#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/sources/reviews_answer/reviews_answer.h"

static reviews_answer_work reviews_answer_audit_array_work;
static uint16_t reviews_answer_audit_array_sink_count;
static char reviews_answer_audit_array_body[20000];
static char reviews_answer_audit_array_envelope[20000];

static void reviews_answer_audit_array_sink(void *context, const reviews_answer_item *item) {
    (void)context;
    (void)item;
    reviews_answer_audit_array_sink_count += 1U;
}

static const reviews_answer_sink_ops reviews_answer_audit_array_sink_ops = {.sink = reviews_answer_audit_array_sink};

static void reviews_answer_audit_array_reset(void) {
    memset(&reviews_answer_audit_array_work, 0, sizeof reviews_answer_audit_array_work);
    reviews_answer_audit_array_sink_count = 0;
    reviews_answer_audit_array_work.sink = &reviews_answer_audit_array_sink_ops;
    memcpy(reviews_answer_audit_array_work.target_account, "100001", 6);
    memcpy(reviews_answer_audit_array_work.target_location, "200002", 6);
    reviews_answer_audit_array_work.target_account_bytes = 6;
    reviews_answer_audit_array_work.target_location_bytes = 6;
    reviews_answer_audit_array_work.has_target = 1;
}

static bool reviews_answer_audit_array_open_array(const char *body) {
    reviews_answer_audit_array_reset();
    if (!reviews_answer_reader_open(&reviews_answer_audit_array_work.reader, core_str_from_cstr(body))) return false;
    return reviews_answer_next_tok(&reviews_answer_audit_array_work.reader) == JP_BEGIN_ARR;
}

static bool reviews_answer_audit_array_parse_direct(const char *body) {
    if (!reviews_answer_audit_array_open_array(body)) return false;
    return reviews_answer_parse_reviews_array(&reviews_answer_audit_array_work, core_str_from_cstr(body));
}

static bool reviews_answer_audit_array_parse_direct_cutoff(const char *body, int64_t utc, uint32_t nanos) {
    if (!reviews_answer_audit_array_open_array(body)) return false;
    reviews_answer_audit_array_work.cutoff.utc = utc;
    reviews_answer_audit_array_work.cutoff.nanos = nanos;
    return reviews_answer_parse_reviews_array(&reviews_answer_audit_array_work, core_str_from_cstr(body));
}

static bool reviews_answer_audit_array_parse_envelope(const char *body) {
    reviews_answer_audit_array_reset();
    return reviews_answer_parse_envelope(&reviews_answer_audit_array_work, core_str_from_cstr(body),
                                         &reviews_answer_audit_array_sink_ops, NULL);
}

static bool reviews_answer_audit_array_parse_envelope_cutoff(const char *body, int64_t utc, uint32_t nanos) {
    reviews_answer_audit_array_reset();
    reviews_answer_audit_array_work.cutoff.utc = utc;
    reviews_answer_audit_array_work.cutoff.nanos = nanos;
    return reviews_answer_parse_envelope(&reviews_answer_audit_array_work, core_str_from_cstr(body),
                                         &reviews_answer_audit_array_sink_ops, NULL);
}

static bool reviews_answer_audit_array_many(char *room, size_t cap, uint16_t count, bool wrapped) {
    static const char outer_prefix[] = "{\"reviews\":";
    static const char outer_suffix[] = "}";
    static const char item[] =
        "{\"reviewId\":\"rev-many\",\"name\":\"accounts/100001/locations/200002/reviews/rev-many\","
        "\"starRating\":\"FIVE\",\"comment\":\"ok\",\"updateTime\":\"2026-02-01T08:00:00Z\"}";
    size_t outer_prefix_len = wrapped ? sizeof outer_prefix - 1U : 0U;
    size_t outer_suffix_len = wrapped ? sizeof outer_suffix - 1U : 0U;
    size_t item_len = sizeof item - 1U;
    size_t used = outer_prefix_len;
    if (outer_prefix_len + outer_suffix_len + 3U > cap) return false;
    if (wrapped) memcpy(room, outer_prefix, outer_prefix_len);
    room[used++] = '[';
    for (uint16_t index = 0; index < count; index++) {
        if (index > 0U) {
            if (used + 1U >= cap) return false;
            room[used] = ',';
            used += 1U;
        }
        if (used + item_len + outer_suffix_len + 2U > cap) return false;
        memcpy(room + used, item, item_len);
        used += item_len;
    }
    room[used++] = ']';
    if (wrapped) memcpy(room + used, outer_suffix, outer_suffix_len);
    used += outer_suffix_len;
    room[used] = '\0';
    return true;
}

static bool reviews_answer_audit_array_wrap(char *room, size_t cap, const char *bare) {
    static const char prefix[] = "{\"reviews\":";
    static const char suffix[] = "}";
    size_t prefix_len = sizeof prefix - 1U;
    size_t bare_len = strlen(bare);
    size_t suffix_len = sizeof suffix - 1U;
    if (prefix_len + bare_len + suffix_len + 1U > cap) return false;
    memcpy(room, prefix, prefix_len);
    memcpy(room + prefix_len, bare, bare_len);
    memcpy(room + prefix_len + bare_len, suffix, suffix_len + 1U);
    return true;
}

static void reviews_answer_audit_array_50_reviews_accepted(ctest_t *test) {
    CHECK(test, reviews_answer_audit_array_many(reviews_answer_audit_array_body,
                                                sizeof reviews_answer_audit_array_body, 50, true));
    CHECK(test, reviews_answer_audit_array_parse_envelope(reviews_answer_audit_array_body));
    CHECK_EQ_U64(test, reviews_answer_audit_array_sink_count, 50);
    CHECK_EQ_U64(test, reviews_answer_audit_array_work.sum.reviews, 50);
    CHECK_EQ_U64(test, reviews_answer_audit_array_work.sum.accepted, 50);
    CHECK_EQ_U64(test, reviews_answer_audit_array_work.sum.dropped, 0);
    CHECK(test, reviews_answer_audit_array_many(reviews_answer_audit_array_body,
                                                sizeof reviews_answer_audit_array_body, 50, false));
    CHECK(test, reviews_answer_audit_array_parse_direct(reviews_answer_audit_array_body));
    CHECK_EQ_U64(test, reviews_answer_audit_array_sink_count, 50);
    CHECK_EQ_U64(test, reviews_answer_audit_array_work.sum.reviews, 50);
    CHECK_EQ_U64(test, reviews_answer_audit_array_work.sum.accepted, 50);
}

static void reviews_answer_audit_array_51_reviews_refused(ctest_t *test) {
    CHECK(test, reviews_answer_audit_array_many(reviews_answer_audit_array_body,
                                                sizeof reviews_answer_audit_array_body, 51, true));
    CHECK(test, !reviews_answer_audit_array_parse_envelope(reviews_answer_audit_array_body));
    CHECK_EQ_U64(test, reviews_answer_audit_array_sink_count, 50);
    CHECK_EQ_U64(test, reviews_answer_audit_array_work.sum.reviews, 50);
    CHECK_EQ_U64(test, reviews_answer_audit_array_work.sum.accepted, 50);
    CHECK_EQ_U64(test, reviews_answer_audit_array_work.sum.dropped, 0);
    CHECK(test, reviews_answer_audit_array_many(reviews_answer_audit_array_body,
                                                sizeof reviews_answer_audit_array_body, 51, false));
    CHECK(test, !reviews_answer_audit_array_parse_direct(reviews_answer_audit_array_body));
    CHECK_EQ_U64(test, reviews_answer_audit_array_sink_count, 50);
    CHECK_EQ_U64(test, reviews_answer_audit_array_work.sum.reviews, 50);
    CHECK_EQ_U64(test, reviews_answer_audit_array_work.sum.accepted, 50);
    CHECK_EQ_U64(test, reviews_answer_audit_array_work.sum.dropped, 0);
}

static void reviews_answer_audit_array_page_limit_drops_items(ctest_t *test) {
    static const char body[] =
        "{\"reviews\":[{\"reviewId\":\"rev-1\",\"name\":\"n\",\"starRating\":\"FIVE\","
        "\"comment\":\"ok\",\"updateTime\":\"2026-02-01T08:00:00Z\"}]}";
    CHECK(test, reviews_answer_audit_array_open_array(
                    "[{\"reviewId\":\"rev-1\",\"name\":\"n\",\"starRating\":\"FIVE\","
                    "\"comment\":\"ok\",\"updateTime\":\"2026-02-01T08:00:00Z\"}]"));
    reviews_answer_audit_array_work.sum.accepted = 50;
    CHECK(test, reviews_answer_parse_reviews_array(
                    &reviews_answer_audit_array_work,
                    core_str_from_cstr("[{\"reviewId\":\"rev-1\",\"name\":\"n\",\"starRating\":\"FIVE\","
                                       "\"comment\":\"ok\",\"updateTime\":\"2026-02-01T08:00:00Z\"}]")));
    CHECK_EQ_U64(test, reviews_answer_audit_array_sink_count, 0);
    CHECK_EQ_U64(test, reviews_answer_audit_array_work.sum.accepted, 50);
    CHECK_EQ_U64(test, reviews_answer_audit_array_work.sum.dropped, 1);
    reviews_answer_audit_array_reset();
    reviews_answer_audit_array_work.sum.accepted = 50;
    CHECK(test, reviews_answer_parse_envelope(&reviews_answer_audit_array_work, core_str_from_cstr(body),
                                               &reviews_answer_audit_array_sink_ops, NULL));
    CHECK_EQ_U64(test, reviews_answer_audit_array_sink_count, 0);
    CHECK_EQ_U64(test, reviews_answer_audit_array_work.sum.reviews, 1);
    CHECK_EQ_U64(test, reviews_answer_audit_array_work.sum.accepted, 50);
    CHECK_EQ_U64(test, reviews_answer_audit_array_work.sum.dropped, 1);
}

static void reviews_answer_audit_array_non_object_items_refused(ctest_t *test) {
    static const char *const bad_arrays[] = {"[1]", "[null]", "[\"x\"]", "[[]]", "[true]"};
    for (size_t index = 0; index < sizeof bad_arrays / sizeof bad_arrays[0]; index++) {
        CHECK(test, !reviews_answer_audit_array_parse_direct(bad_arrays[index]));
        CHECK_EQ_U64(test, reviews_answer_audit_array_work.sum.reviews, 0);
        CHECK_EQ_U64(test, reviews_answer_audit_array_work.sum.accepted, 0);
        CHECK_EQ_U64(test, reviews_answer_audit_array_sink_count, 0);
    }
    CHECK(test, reviews_answer_audit_array_parse_direct("[]"));
    CHECK_EQ_U64(test, reviews_answer_audit_array_work.sum.reviews, 0);
    CHECK_EQ_U64(test, reviews_answer_audit_array_work.sum.accepted, 0);
    CHECK(test, !reviews_answer_audit_array_parse_envelope("{\"reviews\":[1]}"));
    CHECK_EQ_U64(test, reviews_answer_audit_array_sink_count, 0);
    CHECK_EQ_U64(test, reviews_answer_audit_array_work.sum.reviews, 0);
}

static void reviews_answer_audit_array_cutoff_at_and_before_dropped(ctest_t *test) {
    static const char at_cutoff[] =
        "[{\"reviewId\":\"rev-a\",\"name\":\"n\",\"starRating\":\"FIVE\",\"comment\":\"ok\","
        "\"updateTime\":\"2026-02-01T08:00:00Z\"}]";
    static const char before_cutoff[] =
        "[{\"reviewId\":\"rev-b\",\"name\":\"n\",\"starRating\":\"FIVE\",\"comment\":\"ok\","
        "\"updateTime\":\"2026-02-01T07:59:59Z\"}]";
    static const char *const bodies[] = {at_cutoff, before_cutoff};
    for (size_t index = 0; index < sizeof bodies / sizeof bodies[0]; index++) {
        CHECK(test, reviews_answer_audit_array_parse_direct_cutoff(bodies[index], 1769932800, 0));
        CHECK_EQ_U64(test, reviews_answer_audit_array_work.sum.reviews, 1);
        CHECK_EQ_U64(test, reviews_answer_audit_array_work.sum.accepted, 0);
        CHECK_EQ_U64(test, reviews_answer_audit_array_work.sum.dropped, 1);
        CHECK_EQ_U64(test, reviews_answer_audit_array_work.sum.hit_cutoff, 1);
        CHECK_EQ_U64(test, reviews_answer_audit_array_work.sum.has_newest, 0);
        CHECK_EQ_U64(test, reviews_answer_audit_array_sink_count, 0);
    }
}

static void reviews_answer_audit_array_cutoff_nanos_boundary(ctest_t *test) {
    static const char equal_nanos[] =
        "[{\"reviewId\":\"rev-a\",\"name\":\"n\",\"starRating\":\"FIVE\",\"comment\":\"ok\","
        "\"updateTime\":\"2026-02-01T08:00:00.000000500Z\"}]";
    static const char greater_nanos[] =
        "[{\"reviewId\":\"rev-b\",\"name\":\"n\",\"starRating\":\"FIVE\",\"comment\":\"ok\","
        "\"updateTime\":\"2026-02-01T08:00:00.000000501Z\"}]";
    CHECK(test, reviews_answer_audit_array_parse_direct_cutoff(equal_nanos, 1769932800, 500));
    CHECK_EQ_U64(test, reviews_answer_audit_array_work.sum.accepted, 0);
    CHECK_EQ_U64(test, reviews_answer_audit_array_work.sum.dropped, 1);
    CHECK(test, reviews_answer_audit_array_parse_direct_cutoff(greater_nanos, 1769932800, 500));
    CHECK_EQ_U64(test, reviews_answer_audit_array_work.sum.accepted, 1);
    CHECK_EQ_U64(test, reviews_answer_audit_array_work.sum.dropped, 0);
    CHECK_EQ_U64(test, reviews_answer_audit_array_sink_count, 1);
}

static void reviews_answer_audit_array_order_rule_after_first_drop(ctest_t *test) {
    static const char dropped_then_newer[] =
        "[{\"reviewId\":\"rev-a\",\"name\":\"n\",\"starRating\":\"FIVE\",\"comment\":\"ok\","
        "\"updateTime\":\"2026-02-01T08:00:00Z\"},"
        "{\"reviewId\":\"rev-b\",\"name\":\"n\",\"starRating\":\"FIVE\",\"comment\":\"ok\","
        "\"updateTime\":\"2026-02-01T09:00:00Z\"}]";
    CHECK(test, reviews_answer_audit_array_parse_direct_cutoff(dropped_then_newer, 1769932800, 0));
    CHECK_EQ_U64(test, reviews_answer_audit_array_work.sum.reviews, 2);
    CHECK_EQ_U64(test, reviews_answer_audit_array_work.sum.accepted, 0);
    CHECK_EQ_U64(test, reviews_answer_audit_array_work.sum.dropped, 2);
    CHECK_EQ_U64(test, reviews_answer_audit_array_work.sum.hit_cutoff, 1);
    CHECK_EQ_U64(test, reviews_answer_audit_array_work.sum.has_newest, 0);
    CHECK_EQ_U64(test, reviews_answer_audit_array_sink_count, 0);
}

static void reviews_answer_audit_array_order_rule_envelope_after_first_drop(ctest_t *test) {
    static const char accepted_then_dropped[] =
        "[{\"reviewId\":\"rev-c\",\"name\":\"n\",\"starRating\":\"FIVE\",\"comment\":\"ok\","
        "\"updateTime\":\"2026-02-01T09:00:00Z\"},"
        "{\"reviewId\":\"rev-d\",\"name\":\"n\",\"starRating\":\"FIVE\",\"comment\":\"ok\","
        "\"updateTime\":\"2026-02-01T08:00:00Z\"},"
        "{\"reviewId\":\"rev-e\",\"name\":\"n\",\"starRating\":\"FIVE\",\"comment\":\"ok\","
        "\"updateTime\":\"2026-02-01T10:00:00Z\"}]";
    CHECK(test, reviews_answer_audit_array_wrap(reviews_answer_audit_array_envelope,
                                               sizeof reviews_answer_audit_array_envelope, accepted_then_dropped));
    CHECK(test, reviews_answer_audit_array_parse_envelope_cutoff(reviews_answer_audit_array_envelope,
                                                                 1769932800, 0));
    CHECK_EQ_U64(test, reviews_answer_audit_array_work.sum.reviews, 3);
    CHECK_EQ_U64(test, reviews_answer_audit_array_work.sum.accepted, 1);
    CHECK_EQ_U64(test, reviews_answer_audit_array_work.sum.dropped, 2);
    CHECK_EQ_U64(test, reviews_answer_audit_array_work.sum.hit_cutoff, 1);
    CHECK_EQ_U64(test, reviews_answer_audit_array_work.sum.has_newest, 1);
    CHECK_EQ_I64(test, reviews_answer_audit_array_work.sum.newest.utc, 1769936400);
    CHECK_EQ_U64(test, reviews_answer_audit_array_sink_count, 1);
}

static void reviews_answer_audit_array_dropped_no_text_not_counted(ctest_t *test) {
    static const char body[] =
        "[{\"reviewId\":\"rev-a\",\"name\":\"n\",\"starRating\":\"FIVE\","
        "\"updateTime\":\"2026-02-01T07:00:00Z\"}]";
    CHECK(test, reviews_answer_audit_array_parse_direct_cutoff(body, 1769932800, 0));
    CHECK_EQ_U64(test, reviews_answer_audit_array_work.sum.reviews, 1);
    CHECK_EQ_U64(test, reviews_answer_audit_array_work.sum.accepted, 0);
    CHECK_EQ_U64(test, reviews_answer_audit_array_work.sum.dropped, 1);
    CHECK_EQ_U64(test, reviews_answer_audit_array_work.sum.no_text, 0);
    CHECK_EQ_U64(test, reviews_answer_audit_array_sink_count, 0);
}

CTEST_SUITE("reviews_answer_audit_array",
            {"50_reviews_accepted", reviews_answer_audit_array_50_reviews_accepted},
            {"51_reviews_refused", reviews_answer_audit_array_51_reviews_refused},
            {"page_limit_drops_items", reviews_answer_audit_array_page_limit_drops_items},
            {"non_object_items_refused", reviews_answer_audit_array_non_object_items_refused},
            {"cutoff_at_and_before_dropped", reviews_answer_audit_array_cutoff_at_and_before_dropped},
            {"cutoff_nanos_boundary", reviews_answer_audit_array_cutoff_nanos_boundary},
            {"order_rule_after_first_drop", reviews_answer_audit_array_order_rule_after_first_drop},
            {"order_rule_envelope_after_first_drop",
             reviews_answer_audit_array_order_rule_envelope_after_first_drop},
            {"dropped_no_text_not_counted", reviews_answer_audit_array_dropped_no_text_not_counted})
