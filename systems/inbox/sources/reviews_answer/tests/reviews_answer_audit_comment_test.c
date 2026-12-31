#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/sources/reviews_answer/reviews_answer.h"

static const char reviews_answer_audit_comment_prefix[] =
    "{\"reviews\":[{\"reviewId\":\"rev-1\","
    "\"name\":\"accounts/100001/locations/200002/reviews/rev-1\","
    "\"starRating\":\"FIVE\",\"updateTime\":\"2026-02-01T08:00:00Z\",\"comment\":\"";
static const char reviews_answer_audit_comment_suffix[] = "\"}]}";

static reviews_answer_work reviews_answer_audit_comment_work;
static reviews_answer_item reviews_answer_audit_comment_last;
static uint16_t reviews_answer_audit_comment_sink_count;
static char reviews_answer_audit_comment_body[40000];
static char reviews_answer_audit_comment_content[26000];
static char reviews_answer_audit_comment_decoded[16384];
static char reviews_answer_audit_comment_huge_body[1049000];
static char reviews_answer_audit_comment_item_bytes[sizeof(reviews_answer_item)];

static void reviews_answer_audit_comment_sink(void *context, const reviews_answer_item *item) {
    (void)context;
    memcpy(&reviews_answer_audit_comment_last, item, sizeof reviews_answer_audit_comment_last);
    reviews_answer_audit_comment_sink_count += 1U;
}

static void reviews_answer_audit_comment_reset(void) {
    memset(&reviews_answer_audit_comment_work, 0, sizeof reviews_answer_audit_comment_work);
    memset(&reviews_answer_audit_comment_last, 0, sizeof reviews_answer_audit_comment_last);
    reviews_answer_audit_comment_sink_count = 0;
    memcpy(reviews_answer_audit_comment_work.target_account, "100001", 6);
    memcpy(reviews_answer_audit_comment_work.target_location, "200002", 6);
    reviews_answer_audit_comment_work.target_account_bytes = 6;
    reviews_answer_audit_comment_work.target_location_bytes = 6;
    reviews_answer_audit_comment_work.has_target = 1;
}

static bool reviews_answer_audit_comment_build(char *room, size_t cap, const char *content, size_t content_len) {
    size_t prefix_len = sizeof reviews_answer_audit_comment_prefix - 1U;
    size_t suffix_len = sizeof reviews_answer_audit_comment_suffix - 1U;
    if (prefix_len + content_len + suffix_len + 1U > cap) return false;
    memcpy(room, reviews_answer_audit_comment_prefix, prefix_len);
    if (content_len > 0U) memcpy(room + prefix_len, content, content_len);
    memcpy(room + prefix_len + content_len, reviews_answer_audit_comment_suffix, suffix_len + 1U);
    return true;
}

static const reviews_answer_sink_ops reviews_answer_audit_comment_sink_ops = {.sink = reviews_answer_audit_comment_sink};

static bool reviews_answer_audit_comment_parse(const char *body) {
    reviews_answer_audit_comment_reset();
    return reviews_answer_parse_envelope(&reviews_answer_audit_comment_work, core_str_from_cstr(body),
                                         &reviews_answer_audit_comment_sink_ops, NULL);
}

static void reviews_answer_audit_comment_scratch_limit_accepted(ctest_t *test) {
    uint8_t expected_hash[SOURCES_HASH_BYTES];
    memset(reviews_answer_audit_comment_content, 'a', 16384);
    CHECK(test, reviews_answer_audit_comment_build(reviews_answer_audit_comment_body,
                                                   sizeof reviews_answer_audit_comment_body,
                                                   reviews_answer_audit_comment_content, 16384));
    CHECK(test, reviews_answer_audit_comment_parse(reviews_answer_audit_comment_body));
    CHECK_EQ_U64(test, reviews_answer_audit_comment_sink_count, 1);
    CHECK_EQ_U64(test, reviews_answer_audit_comment_last.text_bytes, 16384);
    CHECK_EQ_U64(test, reviews_answer_audit_comment_last.text_raw_bytes, 16386);
    CHECK_EQ_U64(test, reviews_answer_audit_comment_last.has_comment, 1);
    CHECK(test, reviews_answer_text_hash(core_str_from_cstr(reviews_answer_audit_comment_content), expected_hash));
    CHECK_EQ_MEM(test, reviews_answer_audit_comment_last.text_hash, 32, expected_hash, 32);
}

static void reviews_answer_audit_comment_scratch_overlong_refused(ctest_t *test) {
    memset(reviews_answer_audit_comment_content, 'a', 16385);
    CHECK(test, reviews_answer_audit_comment_build(reviews_answer_audit_comment_body,
                                                   sizeof reviews_answer_audit_comment_body,
                                                   reviews_answer_audit_comment_content, 16385));
    CHECK(test, !reviews_answer_audit_comment_parse(reviews_answer_audit_comment_body));
    CHECK_EQ_U64(test, reviews_answer_audit_comment_sink_count, 0);
    CHECK_EQ_U64(test, reviews_answer_audit_comment_work.sum.reviews, 0);
    CHECK_EQ_U64(test, reviews_answer_audit_comment_work.sum.accepted, 0);
    CHECK_EQ_U64(test, reviews_answer_audit_comment_work.sum.dropped, 0);
    CHECK_EQ_U64(test, reviews_answer_audit_comment_last.text_bytes, 0);
}

static void reviews_answer_audit_comment_fill_escapes(size_t plain_bytes, size_t escape_bytes) {
    memset(reviews_answer_audit_comment_content, 'a', plain_bytes);
    for (size_t index = 0; index < escape_bytes; index++) {
        reviews_answer_audit_comment_content[plain_bytes + index * 2U] = '\\';
        reviews_answer_audit_comment_content[plain_bytes + index * 2U + 1U] = 'n';
    }
}

static void reviews_answer_audit_comment_scratch_escapes_accepted(ctest_t *test) {
    uint8_t expected_hash[SOURCES_HASH_BYTES];
    reviews_answer_audit_comment_fill_escapes(8192, 8192);
    memset(reviews_answer_audit_comment_decoded, 'a', 8192);
    memset(reviews_answer_audit_comment_decoded + 8192, '\n', 8192);
    CHECK(test, reviews_answer_audit_comment_build(reviews_answer_audit_comment_body,
                                                   sizeof reviews_answer_audit_comment_body,
                                                   reviews_answer_audit_comment_content, 24576));
    CHECK(test, reviews_answer_audit_comment_parse(reviews_answer_audit_comment_body));
    CHECK_EQ_U64(test, reviews_answer_audit_comment_sink_count, 1);
    CHECK_EQ_U64(test, reviews_answer_audit_comment_last.text_bytes, 16384);
    CHECK_EQ_U64(test, reviews_answer_audit_comment_last.text_raw_bytes, 24578);
    CHECK(test, reviews_answer_text_hash((core_str_t){reviews_answer_audit_comment_decoded, 16384},
                                         expected_hash));
    CHECK_EQ_MEM(test, reviews_answer_audit_comment_last.text_hash, 32, expected_hash, 32);
}

static void reviews_answer_audit_comment_scratch_escapes_overlong_refused(ctest_t *test) {
    reviews_answer_audit_comment_fill_escapes(8192, 8193);
    CHECK(test, reviews_answer_audit_comment_build(reviews_answer_audit_comment_body,
                                                   sizeof reviews_answer_audit_comment_body,
                                                   reviews_answer_audit_comment_content, 24578));
    CHECK(test, !reviews_answer_audit_comment_parse(reviews_answer_audit_comment_body));
    CHECK_EQ_U64(test, reviews_answer_audit_comment_sink_count, 0);
    CHECK_EQ_U64(test, reviews_answer_audit_comment_work.sum.reviews, 0);
    CHECK_EQ_U64(test, reviews_answer_audit_comment_work.sum.accepted, 0);
}

static void reviews_answer_audit_comment_escape_raw_lengths(ctest_t *test) {
    static const char unicode_content[] = "a\\u0041b";
    static const char newline_content[] = "\\n";
    uint8_t expected_hash[SOURCES_HASH_BYTES];
    CHECK(test, reviews_answer_audit_comment_build(reviews_answer_audit_comment_body,
                                                   sizeof reviews_answer_audit_comment_body,
                                                   unicode_content, sizeof unicode_content - 1U));
    CHECK(test, reviews_answer_audit_comment_parse(reviews_answer_audit_comment_body));
    CHECK_EQ_U64(test, reviews_answer_audit_comment_last.text_bytes, 3);
    CHECK_EQ_U64(test, reviews_answer_audit_comment_last.text_raw_bytes, 10);
    CHECK(test, reviews_answer_text_hash(core_str_from_cstr("aAb"), expected_hash));
    CHECK_EQ_MEM(test, reviews_answer_audit_comment_last.text_hash, 32, expected_hash, 32);
    CHECK(test, reviews_answer_audit_comment_build(reviews_answer_audit_comment_body,
                                                   sizeof reviews_answer_audit_comment_body,
                                                   newline_content, sizeof newline_content - 1U));
    CHECK(test, reviews_answer_audit_comment_parse(reviews_answer_audit_comment_body));
    CHECK_EQ_U64(test, reviews_answer_audit_comment_last.text_bytes, 1);
    CHECK_EQ_U64(test, reviews_answer_audit_comment_last.text_raw_bytes, 4);
}

static void reviews_answer_audit_comment_raw_offset_limit_refused(ctest_t *test) {
    static const char prefix[] = "{\"x\":\"";
    static const char suffix[] =
        "\",\"reviews\":[{\"reviewId\":\"rev-1\",\"name\":\"n\",\"starRating\":\"FIVE\","
        "\"updateTime\":\"2026-02-01T08:00:00Z\",\"comment\":\"ok\"}]}";
    size_t prefix_len = sizeof prefix - 1U;
    size_t suffix_len = sizeof suffix - 1U;
    memcpy(reviews_answer_audit_comment_huge_body, prefix, prefix_len);
    memset(reviews_answer_audit_comment_huge_body + prefix_len, 'a', 1048576);
    memcpy(reviews_answer_audit_comment_huge_body + prefix_len + 1048576, suffix, suffix_len + 1U);
    CHECK(test, !reviews_answer_audit_comment_parse(reviews_answer_audit_comment_huge_body));
    CHECK_EQ_U64(test, reviews_answer_audit_comment_sink_count, 0);
    CHECK_EQ_U64(test, reviews_answer_audit_comment_work.sum.reviews, 0);
    CHECK_EQ_U64(test, reviews_answer_audit_comment_work.sum.accepted, 0);
}

static const char *const reviews_answer_audit_comment_markers[] = {
    "CommentMarker3 secret text", "ReviewerMarker5", "AcctMarker9X", "LocMark7Q",
    "accounts/", "/locations/", "/reviews/", "PRIVATE"
};

static bool reviews_answer_audit_comment_contains(const char *buffer, size_t length, const char *needle) {
    size_t needle_len = strlen(needle);
    if (needle_len == 0U || needle_len > length) return false;
    for (size_t offset = 0; offset + needle_len <= length; offset++) {
        if (memcmp(buffer + offset, needle, needle_len) == 0) return true;
    }
    return false;
}

static void reviews_answer_audit_comment_privacy_check_markers(ctest_t *test) {
    memcpy(reviews_answer_audit_comment_item_bytes, &reviews_answer_audit_comment_last,
           sizeof reviews_answer_audit_comment_last);
    for (size_t index = 0; index < sizeof reviews_answer_audit_comment_markers /
                                           sizeof reviews_answer_audit_comment_markers[0]; index++) {
        CHECK(test, !reviews_answer_audit_comment_contains(reviews_answer_audit_comment_item_bytes,
                                                           sizeof reviews_answer_audit_comment_item_bytes,
                                                           reviews_answer_audit_comment_markers[index]));
    }
}

static void reviews_answer_audit_comment_privacy_no_text_or_name(ctest_t *test) {
    static const char account[] = "AcctMarker9X";
    static const char location[] = "LocMark7Q";
    static const char body[] =
        "{\"reviews\":[{\"reviewId\":\"rev-privacy-17\","
        "\"name\":\"accounts/AcctMarker9X/locations/LocMark7Q/reviews/rev-privacy-17\","
        "\"reviewer\":{\"displayName\":\"ReviewerMarker5\","
        "\"profilePhotoUrl\":\"https://photo.example/PRIVATE\"},"
        "\"starRating\":\"FOUR\",\"comment\":\"CommentMarker3 secret text\","
        "\"updateTime\":\"2026-02-01T08:00:00Z\"}]}";
    reviews_answer_audit_comment_reset();
    memcpy(reviews_answer_audit_comment_work.target_account, account, strlen(account));
    memcpy(reviews_answer_audit_comment_work.target_location, location, strlen(location));
    reviews_answer_audit_comment_work.target_account_bytes = (uint8_t)strlen(account);
    reviews_answer_audit_comment_work.target_location_bytes = (uint8_t)strlen(location);
    CHECK(test, reviews_answer_parse_envelope(&reviews_answer_audit_comment_work, core_str_from_cstr(body),
                                               &reviews_answer_audit_comment_sink_ops, NULL));
    CHECK_EQ_U64(test, reviews_answer_audit_comment_sink_count, 1);
    reviews_answer_audit_comment_privacy_check_markers(test);
    CHECK_EQ_U64(test, reviews_answer_audit_comment_last.review_id_len, 14);
    CHECK_EQ_MEM(test, reviews_answer_audit_comment_last.review_id, 14, "rev-privacy-17", 14);
    CHECK_EQ_U64(test, reviews_answer_audit_comment_last.has_recipient, 1);
    CHECK_EQ_U64(test, reviews_answer_audit_comment_last.recipient_bytes, 14);
}

CTEST_SUITE("reviews_answer_audit_comment",
            {"scratch_limit_accepted", reviews_answer_audit_comment_scratch_limit_accepted},
            {"scratch_overlong_refused", reviews_answer_audit_comment_scratch_overlong_refused},
            {"scratch_escapes_accepted", reviews_answer_audit_comment_scratch_escapes_accepted},
            {"scratch_escapes_overlong_refused",
             reviews_answer_audit_comment_scratch_escapes_overlong_refused},
            {"escape_raw_lengths", reviews_answer_audit_comment_escape_raw_lengths},
            {"raw_offset_limit_refused", reviews_answer_audit_comment_raw_offset_limit_refused},
            {"privacy_no_text_or_name", reviews_answer_audit_comment_privacy_no_text_or_name})
