#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/sources/reviews_answer/reviews_answer.h"

typedef struct reviews_answer_audit_item_builder {
    char *room;
    size_t cap;
    size_t used;
    bool first;
} reviews_answer_audit_item_builder;

typedef struct reviews_answer_audit_item_spec {
    const char *review_id;
    const char *name;
    const char *stars;
    const char *update;
    const char *extra;
    uint32_t include_mask;
} reviews_answer_audit_item_spec;

static reviews_answer_work reviews_answer_audit_item_work;
static reviews_answer_item reviews_answer_audit_item_last;
static uint16_t reviews_answer_audit_item_sink_count;
static char reviews_answer_audit_item_body[1024];
static char reviews_answer_audit_item_envelope[1200];
static char reviews_answer_audit_item_text_buffer[368];

static bool reviews_answer_audit_item_text(reviews_answer_audit_item_builder *builder, const char *text) {
    size_t length = strlen(text);
    if (builder->used + length >= builder->cap) return false;
    memcpy(builder->room + builder->used, text, length);
    builder->used += length;
    builder->room[builder->used] = '\0';
    return true;
}

static bool reviews_answer_audit_item_prefix(reviews_answer_audit_item_builder *builder, const char *key,
                                             bool quoted) {
    if (!builder->first && !reviews_answer_audit_item_text(builder, ",")) return false;
    builder->first = false;
    if (!reviews_answer_audit_item_text(builder, "\"")) return false;
    if (!reviews_answer_audit_item_text(builder, key)) return false;
    return reviews_answer_audit_item_text(builder, quoted ? "\":\"" : "\":");
}

static bool reviews_answer_audit_item_quoted(reviews_answer_audit_item_builder *builder, const char *key,
                                             const char *value) {
    if (!reviews_answer_audit_item_prefix(builder, key, true)) return false;
    if (!reviews_answer_audit_item_text(builder, value)) return false;
    return reviews_answer_audit_item_text(builder, "\"");
}

static bool reviews_answer_audit_item_build_id_name(reviews_answer_audit_item_builder *builder,
                                                     const reviews_answer_audit_item_spec *spec) {
    if ((spec->include_mask & 1U) != 0U &&
        !reviews_answer_audit_item_quoted(builder, "reviewId", spec->review_id)) return false;
    if ((spec->include_mask & 2U) != 0U &&
        !reviews_answer_audit_item_quoted(builder, "name", spec->name)) return false;
    return true;
}

static bool reviews_answer_audit_item_build_star_update(reviews_answer_audit_item_builder *builder,
                                                        const reviews_answer_audit_item_spec *spec) {
    if ((spec->include_mask & 4U) != 0U &&
        !reviews_answer_audit_item_quoted(builder, "starRating", spec->stars)) return false;
    if ((spec->include_mask & 8U) != 0U &&
        !reviews_answer_audit_item_quoted(builder, "updateTime", spec->update)) return false;
    return true;
}

static bool reviews_answer_audit_item_build_extra(reviews_answer_audit_item_builder *builder,
                                                  const reviews_answer_audit_item_spec *spec) {
    if (spec->extra == NULL || spec->extra[0] == '\0') return true;
    if (!builder->first && !reviews_answer_audit_item_text(builder, ",")) return false;
    builder->first = false;
    return reviews_answer_audit_item_text(builder, spec->extra);
}

static bool reviews_answer_audit_item_build(char *room, size_t cap,
                                            const reviews_answer_audit_item_spec *spec) {
    reviews_answer_audit_item_builder builder = {.room = room, .cap = cap, .used = 0, .first = true};
    if (!reviews_answer_audit_item_text(&builder, "{")) return false;
    if (!reviews_answer_audit_item_build_id_name(&builder, spec)) return false;
    if (!reviews_answer_audit_item_build_star_update(&builder, spec)) return false;
    if (!reviews_answer_audit_item_build_extra(&builder, spec)) return false;
    return reviews_answer_audit_item_text(&builder, "}");
}

static bool reviews_answer_audit_item_envelope_build(char *room, size_t cap, const char *item_body) {
    static const char prefix[] = "{\"reviews\":[";
    static const char suffix[] = "]}";
    size_t prefix_len = sizeof prefix - 1U;
    size_t item_len = strlen(item_body);
    size_t suffix_len = sizeof suffix - 1U;
    if (prefix_len + item_len + suffix_len + 1U > cap) return false;
    memcpy(room, prefix, prefix_len);
    memcpy(room + prefix_len, item_body, item_len);
    memcpy(room + prefix_len + item_len, suffix, suffix_len + 1U);
    return true;
}

static void reviews_answer_audit_item_sink(void *context, const reviews_answer_item *item) {
    (void)context;
    memcpy(&reviews_answer_audit_item_last, item, sizeof reviews_answer_audit_item_last);
    reviews_answer_audit_item_sink_count += 1U;
}

static void reviews_answer_audit_item_reset(void) {
    memset(&reviews_answer_audit_item_work, 0, sizeof reviews_answer_audit_item_work);
    memset(&reviews_answer_audit_item_last, 0, sizeof reviews_answer_audit_item_last);
    reviews_answer_audit_item_sink_count = 0;
    memcpy(reviews_answer_audit_item_work.target_account, "100001", 6);
    memcpy(reviews_answer_audit_item_work.target_location, "200002", 6);
    reviews_answer_audit_item_work.target_account_bytes = 6;
    reviews_answer_audit_item_work.target_location_bytes = 6;
    reviews_answer_audit_item_work.has_target = 1;
}

static uint8_t reviews_answer_audit_item_parse(const char *body) {
    reviews_answer_audit_item_reset();
    if (!reviews_answer_reader_open(&reviews_answer_audit_item_work.reader, core_str_from_cstr(body))) return 255;
    if (reviews_answer_next_tok(&reviews_answer_audit_item_work.reader) != JP_BEGIN_OBJ) return 254;
    return reviews_answer_parse_item(&reviews_answer_audit_item_work, core_str_from_cstr(body),
                                     &reviews_answer_audit_item_last);
}

static bool reviews_answer_audit_item_envelope_parse(const char *item_body) {
    if (!reviews_answer_audit_item_envelope_build(reviews_answer_audit_item_envelope,
                                                  sizeof reviews_answer_audit_item_envelope, item_body)) return false;
    reviews_answer_audit_item_reset();
    static const reviews_answer_sink_ops sink_ops = {.sink = reviews_answer_audit_item_sink};
    return reviews_answer_parse_envelope(&reviews_answer_audit_item_work,
                                         core_str_from_cstr(reviews_answer_audit_item_envelope),
                                         &sink_ops, NULL);
}

static reviews_answer_audit_item_spec reviews_answer_audit_item_valid_spec(void) {
    reviews_answer_audit_item_spec spec = {
        .review_id = "rev-1",
        .name = "accounts/100001/locations/200002/reviews/rev-1",
        .stars = "FIVE",
        .update = "2026-02-01T08:00:00Z",
        .extra = "\"comment\":\"ok\"",
        .include_mask = 15U
    };
    return spec;
}

static bool reviews_answer_audit_item_hash_zero(const uint8_t *hash) {
    for (size_t index = 0; index < SOURCES_HASH_BYTES; index++) {
        if (hash[index] != 0U) return false;
    }
    return true;
}

static void reviews_answer_audit_item_missing_required_keys_refused(ctest_t *test) {
    static const uint32_t masks[] = {14U, 13U, 11U, 7U};
    for (size_t index = 0; index < sizeof masks / sizeof masks[0]; index++) {
        reviews_answer_audit_item_spec spec = reviews_answer_audit_item_valid_spec();
        spec.include_mask = masks[index];
        CHECK(test, reviews_answer_audit_item_build(reviews_answer_audit_item_body,
                                                   sizeof reviews_answer_audit_item_body, &spec));
        CHECK_EQ_U64(test, reviews_answer_audit_item_parse(reviews_answer_audit_item_body), 3);
        CHECK(test, !reviews_answer_audit_item_envelope_parse(reviews_answer_audit_item_body));
        CHECK_EQ_U64(test, reviews_answer_audit_item_sink_count, 0);
        CHECK_EQ_U64(test, reviews_answer_audit_item_work.sum.reviews, 0);
        CHECK_EQ_U64(test, reviews_answer_audit_item_work.sum.accepted, 0);
        CHECK_EQ_U64(test, reviews_answer_audit_item_work.sum.dropped, 0);
    }
}

static void reviews_answer_audit_item_duplicate_review_id_refused(ctest_t *test) {
    reviews_answer_audit_item_spec spec = reviews_answer_audit_item_valid_spec();
    spec.extra = "\"comment\":\"ok\",\"reviewId\":\"rev-2\"";
    CHECK(test, reviews_answer_audit_item_build(reviews_answer_audit_item_body,
                                               sizeof reviews_answer_audit_item_body, &spec));
    CHECK_EQ_U64(test, reviews_answer_audit_item_parse(reviews_answer_audit_item_body), 3);
    CHECK(test, !reviews_answer_audit_item_envelope_parse(reviews_answer_audit_item_body));
    CHECK_EQ_U64(test, reviews_answer_audit_item_sink_count, 0);
}

static void reviews_answer_audit_item_duplicate_name_refused(ctest_t *test) {
    reviews_answer_audit_item_spec spec = reviews_answer_audit_item_valid_spec();
    spec.extra = "\"comment\":\"ok\",\"name\":\"bogus\"";
    CHECK(test, reviews_answer_audit_item_build(reviews_answer_audit_item_body,
                                               sizeof reviews_answer_audit_item_body, &spec));
    CHECK_EQ_U64(test, reviews_answer_audit_item_parse(reviews_answer_audit_item_body), 3);
    CHECK(test, !reviews_answer_audit_item_envelope_parse(reviews_answer_audit_item_body));
    CHECK_EQ_U64(test, reviews_answer_audit_item_sink_count, 0);
}

static void reviews_answer_audit_item_duplicate_star_refused(ctest_t *test) {
    reviews_answer_audit_item_spec spec = reviews_answer_audit_item_valid_spec();
    spec.extra = "\"comment\":\"ok\",\"starRating\":\"ONE\"";
    CHECK(test, reviews_answer_audit_item_build(reviews_answer_audit_item_body,
                                               sizeof reviews_answer_audit_item_body, &spec));
    CHECK_EQ_U64(test, reviews_answer_audit_item_parse(reviews_answer_audit_item_body), 3);
    CHECK(test, !reviews_answer_audit_item_envelope_parse(reviews_answer_audit_item_body));
    CHECK_EQ_U64(test, reviews_answer_audit_item_sink_count, 0);
}

static void reviews_answer_audit_item_duplicate_update_refused(ctest_t *test) {
    reviews_answer_audit_item_spec spec = reviews_answer_audit_item_valid_spec();
    spec.extra = "\"comment\":\"ok\",\"updateTime\":\"2026-02-02T00:00:00Z\"";
    CHECK(test, reviews_answer_audit_item_build(reviews_answer_audit_item_body,
                                               sizeof reviews_answer_audit_item_body, &spec));
    CHECK_EQ_U64(test, reviews_answer_audit_item_parse(reviews_answer_audit_item_body), 3);
    CHECK(test, !reviews_answer_audit_item_envelope_parse(reviews_answer_audit_item_body));
    CHECK_EQ_U64(test, reviews_answer_audit_item_sink_count, 0);
}

static void reviews_answer_audit_item_duplicate_comment_empty_refused(ctest_t *test) {
    reviews_answer_audit_item_spec spec = reviews_answer_audit_item_valid_spec();
    spec.extra = "\"comment\":\"first\",\"comment\":\"\"";
    CHECK(test, reviews_answer_audit_item_build(reviews_answer_audit_item_body,
                                               sizeof reviews_answer_audit_item_body, &spec));
    CHECK_EQ_U64(test, reviews_answer_audit_item_parse(reviews_answer_audit_item_body), 3);
    CHECK(test, !reviews_answer_audit_item_envelope_parse(reviews_answer_audit_item_body));
    CHECK_EQ_U64(test, reviews_answer_audit_item_sink_count, 0);
}

static void reviews_answer_audit_item_empty_required_strings_refused(ctest_t *test) {
    reviews_answer_audit_item_spec spec = reviews_answer_audit_item_valid_spec();
    spec.review_id = "";
    CHECK(test, reviews_answer_audit_item_build(reviews_answer_audit_item_body,
                                               sizeof reviews_answer_audit_item_body, &spec));
    CHECK_EQ_U64(test, reviews_answer_audit_item_parse(reviews_answer_audit_item_body), 3);
    spec = reviews_answer_audit_item_valid_spec();
    spec.name = "";
    CHECK(test, reviews_answer_audit_item_build(reviews_answer_audit_item_body,
                                               sizeof reviews_answer_audit_item_body, &spec));
    CHECK_EQ_U64(test, reviews_answer_audit_item_parse(reviews_answer_audit_item_body), 3);
}

static void reviews_answer_audit_item_required_key_wrong_types_refused(ctest_t *test) {
    static const reviews_answer_audit_item_spec bad_specs[] = {
        {.review_id = NULL, .name = "n", .stars = "FIVE", .update = "2026-02-01T08:00:00Z",
         .extra = "\"reviewId\":5,\"comment\":\"ok\"", .include_mask = 14U},
        {.review_id = "rev-1", .name = NULL, .stars = "FIVE", .update = "2026-02-01T08:00:00Z",
         .extra = "\"name\":null,\"comment\":\"ok\"", .include_mask = 13U},
        {.review_id = "rev-1", .name = "n", .stars = NULL, .update = "2026-02-01T08:00:00Z",
         .extra = "\"starRating\":5,\"comment\":\"ok\"", .include_mask = 11U},
        {.review_id = "rev-1", .name = "n", .stars = "FIVE", .update = NULL,
         .extra = "\"updateTime\":true,\"comment\":\"ok\"", .include_mask = 7U}
    };
    for (size_t index = 0; index < sizeof bad_specs / sizeof bad_specs[0]; index++) {
        CHECK(test, reviews_answer_audit_item_build(reviews_answer_audit_item_body,
                                                   sizeof reviews_answer_audit_item_body, &bad_specs[index]));
        CHECK_EQ_U64(test, reviews_answer_audit_item_parse(reviews_answer_audit_item_body), 3);
        CHECK(test, !reviews_answer_audit_item_envelope_parse(reviews_answer_audit_item_body));
        CHECK_EQ_U64(test, reviews_answer_audit_item_sink_count, 0);
    }
}

static void reviews_answer_audit_item_comment_types_and_no_text(ctest_t *test) {
    static const char *const bad_comments[] = {
        "\"comment\":5", "\"comment\":true", "\"comment\":{}", "\"comment\":[]", "\"comment\":false"
    };
    for (size_t index = 0; index < sizeof bad_comments / sizeof bad_comments[0]; index++) {
        reviews_answer_audit_item_spec spec = reviews_answer_audit_item_valid_spec();
        spec.extra = bad_comments[index];
        CHECK(test, reviews_answer_audit_item_build(reviews_answer_audit_item_body,
                                                   sizeof reviews_answer_audit_item_body, &spec));
        CHECK_EQ_U64(test, reviews_answer_audit_item_parse(reviews_answer_audit_item_body), 3);
        CHECK(test, !reviews_answer_audit_item_envelope_parse(reviews_answer_audit_item_body));
        CHECK_EQ_U64(test, reviews_answer_audit_item_sink_count, 0);
    }
    CHECK_EQ_U64(test, reviews_answer_audit_item_parse(
                          "{\"reviewId\":\"rev-1\",\"name\":\"n\",\"starRating\":\"FIVE\","
                          "\"updateTime\":\"2026-02-01T08:00:00Z\",\"comment\":null}"), 1);
    CHECK_EQ_U64(test, reviews_answer_audit_item_last.has_comment, 0);
    CHECK_EQ_U64(test, reviews_answer_audit_item_last.text_bytes, 0);
    CHECK_EQ_U64(test, reviews_answer_audit_item_parse(
                          "{\"reviewId\":\"rev-1\",\"name\":\"n\",\"starRating\":\"FIVE\","
                          "\"updateTime\":\"2026-02-01T08:00:00Z\",\"comment\":\"\"}"), 1);
    CHECK_EQ_U64(test, reviews_answer_audit_item_last.has_comment, 0);
}

static void reviews_answer_audit_item_create_time_types_and_default(ctest_t *test) {
    static const char *const bad_create[] = {
        "5", "null", "true", "[]", "{}", "\"not-a-date\""
    };
    for (size_t index = 0; index < sizeof bad_create / sizeof bad_create[0]; index++) {
        reviews_answer_audit_item_spec spec = reviews_answer_audit_item_valid_spec();
        char extra[128];
        size_t used = (size_t)0;
        memcpy(extra, "\"comment\":\"ok\",\"createTime\":", 29);
        used = 29;
        memcpy(extra + used, bad_create[index], strlen(bad_create[index]));
        used += strlen(bad_create[index]);
        extra[used] = '\0';
        spec.extra = extra;
        CHECK(test, reviews_answer_audit_item_build(reviews_answer_audit_item_body,
                                                   sizeof reviews_answer_audit_item_body, &spec));
        CHECK_EQ_U64(test, reviews_answer_audit_item_parse(reviews_answer_audit_item_body), 3);
    }
    reviews_answer_audit_item_spec spec = reviews_answer_audit_item_valid_spec();
    spec.extra = "\"comment\":\"ok\",\"createTime\":\"2026-01-31T20:00:00Z\"";
    CHECK(test, reviews_answer_audit_item_build(reviews_answer_audit_item_body,
                                               sizeof reviews_answer_audit_item_body, &spec));
    CHECK_EQ_U64(test, reviews_answer_audit_item_parse(reviews_answer_audit_item_body), 0);
    CHECK_EQ_I64(test, reviews_answer_audit_item_last.created.utc, 1769889600);
    CHECK_EQ_I64(test, reviews_answer_audit_item_last.updated.utc, 1769932800);
}

static void reviews_answer_audit_item_reply_types(ctest_t *test) {
    static const char *const bad_replies[] = {
        "\"reviewReply\":\"text\"", "\"reviewReply\":5", "\"reviewReply\":[]", "\"reviewReply\":true"
    };
    for (size_t index = 0; index < sizeof bad_replies / sizeof bad_replies[0]; index++) {
        reviews_answer_audit_item_spec spec = reviews_answer_audit_item_valid_spec();
        char extra[96];
        memcpy(extra, "\"comment\":\"ok\",", 16);
        memcpy(extra + 16, bad_replies[index], strlen(bad_replies[index]) + 1U);
        spec.extra = extra;
        CHECK(test, reviews_answer_audit_item_build(reviews_answer_audit_item_body,
                                                   sizeof reviews_answer_audit_item_body, &spec));
        CHECK_EQ_U64(test, reviews_answer_audit_item_parse(reviews_answer_audit_item_body), 3);
    }
    CHECK_EQ_U64(test, reviews_answer_audit_item_parse(
                          "{\"reviewId\":\"rev-1\",\"name\":\"n\",\"starRating\":\"FIVE\","
                          "\"updateTime\":\"2026-02-01T08:00:00Z\",\"comment\":\"ok\",\"reviewReply\":null}"), 0);
    CHECK_EQ_U64(test, reviews_answer_audit_item_last.has_reply, 0);
    CHECK_EQ_U64(test, reviews_answer_audit_item_parse(
                          "{\"reviewId\":\"rev-1\",\"name\":\"n\",\"starRating\":\"FIVE\","
                          "\"updateTime\":\"2026-02-01T08:00:00Z\",\"comment\":\"ok\","
                          "\"reviewReply\":{\"comment\":\"x\",\"nested\":[1,2]}}"), 0);
    CHECK_EQ_U64(test, reviews_answer_audit_item_last.has_reply, 1);
}

static void reviews_answer_audit_item_star_rating_words(ctest_t *test) {
    static const char *const words[] = {
        "STAR_RATING_UNSPECIFIED", "ONE", "TWO", "THREE", "FOUR", "FIVE"
    };
    for (size_t index = 0; index < sizeof words / sizeof words[0]; index++) {
        reviews_answer_audit_item_spec spec = reviews_answer_audit_item_valid_spec();
        spec.stars = words[index];
        CHECK(test, reviews_answer_audit_item_build(reviews_answer_audit_item_body,
                                                   sizeof reviews_answer_audit_item_body, &spec));
        CHECK_EQ_U64(test, reviews_answer_audit_item_parse(reviews_answer_audit_item_body), 0);
        CHECK_EQ_U64(test, reviews_answer_audit_item_last.stars, index);
    }
}

static void reviews_answer_audit_item_star_rating_unknown_refused(ctest_t *test) {
    static const char *const bad_words[] = {"SIX", "", "five", "FIVE ", "ZERO", "one"};
    for (size_t index = 0; index < sizeof bad_words / sizeof bad_words[0]; index++) {
        reviews_answer_audit_item_spec spec = reviews_answer_audit_item_valid_spec();
        spec.stars = bad_words[index];
        CHECK(test, reviews_answer_audit_item_build(reviews_answer_audit_item_body,
                                                   sizeof reviews_answer_audit_item_body, &spec));
        CHECK_EQ_U64(test, reviews_answer_audit_item_parse(reviews_answer_audit_item_body), 3);
        CHECK(test, !reviews_answer_audit_item_envelope_parse(reviews_answer_audit_item_body));
        CHECK_EQ_U64(test, reviews_answer_audit_item_sink_count, 0);
    }
}

static void reviews_answer_audit_item_review_id_length_boundaries(ctest_t *test) {
    reviews_answer_audit_item_spec spec = reviews_answer_audit_item_valid_spec();
    memset(reviews_answer_audit_item_text_buffer, 'r', 257);
    reviews_answer_audit_item_text_buffer[256] = '\0';
    spec.review_id = reviews_answer_audit_item_text_buffer;
    spec.name = "n";
    CHECK(test, reviews_answer_audit_item_build(reviews_answer_audit_item_body,
                                               sizeof reviews_answer_audit_item_body, &spec));
    CHECK_EQ_U64(test, reviews_answer_audit_item_parse(reviews_answer_audit_item_body), 0);
    CHECK_EQ_U64(test, reviews_answer_audit_item_last.review_id_len, 256);
    reviews_answer_audit_item_text_buffer[256] = 'r';
    reviews_answer_audit_item_text_buffer[257] = '\0';
    CHECK(test, reviews_answer_audit_item_build(reviews_answer_audit_item_body,
                                               sizeof reviews_answer_audit_item_body, &spec));
    CHECK_EQ_U64(test, reviews_answer_audit_item_parse(reviews_answer_audit_item_body), 3);
    CHECK(test, !reviews_answer_audit_item_envelope_parse(reviews_answer_audit_item_body));
    CHECK_EQ_U64(test, reviews_answer_audit_item_sink_count, 0);
}

static void reviews_answer_audit_item_name_length_boundaries(ctest_t *test) {
    reviews_answer_audit_item_spec spec = reviews_answer_audit_item_valid_spec();
    memset(reviews_answer_audit_item_text_buffer, 'n', 360);
    reviews_answer_audit_item_text_buffer[360] = '\0';
    spec.name = reviews_answer_audit_item_text_buffer;
    CHECK(test, reviews_answer_audit_item_build(reviews_answer_audit_item_body,
                                               sizeof reviews_answer_audit_item_body, &spec));
    CHECK_EQ_U64(test, reviews_answer_audit_item_parse(reviews_answer_audit_item_body), 0);
    CHECK_EQ_U64(test, reviews_answer_audit_item_last.has_name, 1);
    CHECK_EQ_U64(test, reviews_answer_audit_item_last.has_name_id, 0);
    reviews_answer_audit_item_text_buffer[360] = 'n';
    reviews_answer_audit_item_text_buffer[361] = '\0';
    CHECK(test, reviews_answer_audit_item_build(reviews_answer_audit_item_body,
                                               sizeof reviews_answer_audit_item_body, &spec));
    CHECK_EQ_U64(test, reviews_answer_audit_item_parse(reviews_answer_audit_item_body), 3);
    CHECK(test, !reviews_answer_audit_item_envelope_parse(reviews_answer_audit_item_body));
    CHECK_EQ_U64(test, reviews_answer_audit_item_sink_count, 0);
}

static void reviews_answer_audit_item_recipient_mismatch_dropped(ctest_t *test) {
    reviews_answer_audit_item_spec spec = reviews_answer_audit_item_valid_spec();
    spec.name = "accounts/100001/locations/200002/reviews/rev-2";
    CHECK(test, reviews_answer_audit_item_build(reviews_answer_audit_item_body,
                                               sizeof reviews_answer_audit_item_body, &spec));
    CHECK_EQ_U64(test, reviews_answer_audit_item_parse(reviews_answer_audit_item_body), 0);
    CHECK_EQ_U64(test, reviews_answer_audit_item_last.has_name_id, 1);
    CHECK_EQ_U64(test, reviews_answer_audit_item_last.name_id_len, 5);
    CHECK_EQ_MEM(test, reviews_answer_audit_item_last.name_id, 5, "rev-2", 5);
    CHECK_EQ_U64(test, reviews_answer_audit_item_last.has_recipient, 0);
    CHECK_EQ_U64(test, reviews_answer_audit_item_last.recipient_bytes, 0);
    CHECK(test, reviews_answer_audit_item_hash_zero(reviews_answer_audit_item_last.recipient_hash));
}

static void reviews_answer_audit_item_recipient_prefix_and_segment_dropped(ctest_t *test) {
    reviews_answer_audit_item_spec spec = reviews_answer_audit_item_valid_spec();
    spec.name = "accounts/999999/locations/200002/reviews/rev-1";
    CHECK(test, reviews_answer_audit_item_build(reviews_answer_audit_item_body,
                                               sizeof reviews_answer_audit_item_body, &spec));
    CHECK_EQ_U64(test, reviews_answer_audit_item_parse(reviews_answer_audit_item_body), 0);
    CHECK_EQ_U64(test, reviews_answer_audit_item_last.has_name_id, 0);
    CHECK_EQ_U64(test, reviews_answer_audit_item_last.has_recipient, 0);
    spec.name = "accounts/100001/locations/200002/reviews/..";
    CHECK(test, reviews_answer_audit_item_build(reviews_answer_audit_item_body,
                                               sizeof reviews_answer_audit_item_body, &spec));
    CHECK_EQ_U64(test, reviews_answer_audit_item_parse(reviews_answer_audit_item_body), 0);
    CHECK_EQ_U64(test, reviews_answer_audit_item_last.has_name_id, 0);
    CHECK_EQ_U64(test, reviews_answer_audit_item_last.has_recipient, 0);
}

static void reviews_answer_audit_item_recipient_without_target_dropped(ctest_t *test) {
    reviews_answer_audit_item_spec spec = reviews_answer_audit_item_valid_spec();
    CHECK(test, reviews_answer_audit_item_build(reviews_answer_audit_item_body,
                                               sizeof reviews_answer_audit_item_body, &spec));
    reviews_answer_audit_item_reset();
    reviews_answer_audit_item_work.has_target = 0;
    CHECK(test, reviews_answer_reader_open(&reviews_answer_audit_item_work.reader,
                                           core_str_from_cstr(reviews_answer_audit_item_body)));
    CHECK_EQ_U64(test, reviews_answer_next_tok(&reviews_answer_audit_item_work.reader), JP_BEGIN_OBJ);
    CHECK_EQ_U64(test, reviews_answer_parse_item(&reviews_answer_audit_item_work,
                                                 core_str_from_cstr(reviews_answer_audit_item_body),
                                                 &reviews_answer_audit_item_last), 0);
    CHECK_EQ_U64(test, reviews_answer_audit_item_last.has_name, 1);
    CHECK_EQ_U64(test, reviews_answer_audit_item_last.has_name_id, 0);
    CHECK_EQ_U64(test, reviews_answer_audit_item_last.has_recipient, 0);
    CHECK_EQ_U64(test, reviews_answer_audit_item_last.recipient_bytes, 0);
}

CTEST_SUITE("reviews_answer_audit_item",
            {"missing_required_keys_refused", reviews_answer_audit_item_missing_required_keys_refused},
            {"duplicate_review_id_refused", reviews_answer_audit_item_duplicate_review_id_refused},
            {"duplicate_name_refused", reviews_answer_audit_item_duplicate_name_refused},
            {"duplicate_star_refused", reviews_answer_audit_item_duplicate_star_refused},
            {"duplicate_update_refused", reviews_answer_audit_item_duplicate_update_refused},
            {"duplicate_comment_empty_refused", reviews_answer_audit_item_duplicate_comment_empty_refused},
            {"empty_required_strings_refused", reviews_answer_audit_item_empty_required_strings_refused},
            {"required_key_wrong_types_refused", reviews_answer_audit_item_required_key_wrong_types_refused},
            {"comment_types_and_no_text", reviews_answer_audit_item_comment_types_and_no_text},
            {"create_time_types_and_default", reviews_answer_audit_item_create_time_types_and_default},
            {"reply_types", reviews_answer_audit_item_reply_types},
            {"star_rating_words", reviews_answer_audit_item_star_rating_words},
            {"star_rating_unknown_refused", reviews_answer_audit_item_star_rating_unknown_refused},
            {"review_id_length_boundaries", reviews_answer_audit_item_review_id_length_boundaries},
            {"name_length_boundaries", reviews_answer_audit_item_name_length_boundaries},
            {"recipient_mismatch_dropped", reviews_answer_audit_item_recipient_mismatch_dropped},
            {"recipient_prefix_and_segment_dropped",
             reviews_answer_audit_item_recipient_prefix_and_segment_dropped},
            {"recipient_without_target_dropped", reviews_answer_audit_item_recipient_without_target_dropped})
