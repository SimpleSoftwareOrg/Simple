#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/instagram/src/instagram_part.h"
#include "systems/posting/channels/instagram/tests/instagram_bench.h"

static posting_content_view instagram_audit_common_view;
static bench_request_buf instagram_audit_common_request;
static char instagram_audit_common_url[INSTAGRAM_IMAGE_URL_MAX + 8];
static char instagram_audit_common_caption[INSTAGRAM_CAPTION_BYTES_MAX + 1u];
static const char instagram_audit_common_bad_utf8[1] = {(char)0xD0};

static const char *const instagram_audit_common_bad_urls[] = {
    "http://cdn.example.invalid/a.jpg",
    "https://cdn.example.invalid",
    "https://user:pass@cdn.example.invalid/a.jpg",
    "https://cdn.example.invalid/a b.jpg",
    "https://cdn.example.invalid/a\\b.jpg",
    "https://cdn.example.invalid:0/a.jpg",
    "https://cdn.example.invalid:65536/a.jpg",
    "https://cdn.example.invalid:/a.jpg",
    "https:///a.jpg",
    "https://\xD0\xB0.example.invalid/a.jpg"
};

static size_t instagram_audit_common_repeat(char *dest, const char *piece, size_t count) {
    size_t piece_len = strlen(piece);
    size_t used = 0;
    for (size_t index = 0; index < count; index++) {
        memcpy(dest + used, piece, piece_len);
        used += piece_len;
    }
    return used;
}

static uint32_t instagram_audit_common_tail_changes(const unsigned char *bytes, size_t len) {
    uint32_t changes = 0;
    for (size_t index = 0; index < len; index++) {
        if (bytes[index] != 0xA5u) changes++;
    }
    return changes;
}

static void instagram_audit_common_form_encode_refuses_null_and_overflow(ctest_t *test) {
    core_buf_t sink;
    char room[8];
    core_str_t key = core_str_from_cstr("key");
    core_str_t value = core_str_from_cstr("value");
    memset(room, 0x5A, sizeof room);
    CHECK_EQ_U64(test, core_buf_init(&sink, room, 4u), 1);
    CHECK_EQ_U64(test, instagram_form_encode_pair(NULL, key, value, true), 0);
    CHECK_EQ_U64(test, instagram_form_encode_pair(&sink, (core_str_t){NULL, 0}, value, true), 0);
    CHECK_EQ_U64(test, instagram_form_encode_pair(&sink, (core_str_t){NULL, 1}, value, true), 0);
    CHECK_EQ_U64(test, instagram_form_encode_pair(&sink, key, (core_str_t){NULL, 1}, true), 0);
    CHECK_EQ_U64(test, instagram_form_encode_pair(&sink, core_str_from_cstr("k"), core_str_from_cstr("abcd"), true), 0);
    CHECK_EQ_U64(test, core_buf_overflow(&sink), 1);
    CHECK_EQ_U64(test, (unsigned char)room[4], 0x5Au);
    CHECK_EQ_U64(test, (unsigned char)room[7], 0x5Au);
}

static void instagram_audit_common_measure_caption_invalid_and_null(ctest_t *test) {
    instagram_caption_stats empty = instagram_measure_caption(core_str_from_cstr(""));
    instagram_caption_stats missing = instagram_measure_caption((core_str_t){NULL, 1});
    instagram_caption_stats invalid = instagram_measure_caption(
        (core_str_t){instagram_audit_common_bad_utf8, 1});
    instagram_caption_stats marked = instagram_measure_caption(core_str_from_cstr("#tag @user a@b # @!"));
    CHECK_EQ_U64(test, empty.valid_utf8, 1);
    CHECK_EQ_U64(test, empty.codepoints, 0);
    CHECK_EQ_U64(test, missing.valid_utf8, 0);
    CHECK_EQ_U64(test, invalid.valid_utf8, 0);
    CHECK_EQ_U64(test, marked.valid_utf8, 1);
    CHECK_EQ_U64(test, marked.hashtags, 1);
    CHECK_EQ_U64(test, marked.mentions, 1);
    CHECK_EQ_U64(test, instagram_check_caption((core_str_t){instagram_audit_common_bad_utf8, 1}, NULL),
                 INSTAGRAM_REFUSE_BAD_UTF8);
}

static void instagram_audit_common_check_caption_refusals(ctest_t *test) {
    size_t length = instagram_audit_common_repeat(instagram_audit_common_caption, "#a ", 31);
    CHECK_EQ_U64(test, instagram_check_caption((core_str_t){instagram_audit_common_caption, length}, NULL),
                 INSTAGRAM_REFUSE_TOO_MANY_HASHTAGS);
    length = instagram_audit_common_repeat(instagram_audit_common_caption, "@user ", 21);
    CHECK_EQ_U64(test, instagram_check_caption((core_str_t){instagram_audit_common_caption, length}, NULL),
                 INSTAGRAM_REFUSE_TOO_MANY_MENTIONS);
    memset(instagram_audit_common_caption, 'a', 2200);
    CHECK_EQ_U64(test, instagram_check_caption(
        (core_str_t){instagram_audit_common_caption, 2200}, NULL), INSTAGRAM_REFUSE_NONE);
    memset(instagram_audit_common_caption, 'a', 2201);
    CHECK_EQ_U64(test, instagram_check_caption(
        (core_str_t){instagram_audit_common_caption, 2201}, NULL), INSTAGRAM_REFUSE_CAPTION_TOO_LONG);
}

static void instagram_audit_common_limits_from_desc_overrides(ctest_t *test) {
    editorial_channel_desc desc;
    instagram_limits defaults = instagram_limits_from_desc(NULL);
    memset(&desc, 0, sizeof desc);
    desc.text_max_chars = 11;
    desc.hashtag_max = 2;
    instagram_limits chosen = instagram_limits_from_desc(&desc);
    CHECK_EQ_U64(test, defaults.caption_max_chars, 2200);
    CHECK_EQ_U64(test, defaults.hashtag_max, 30);
    CHECK_EQ_U64(test, defaults.mention_max, 20);
    CHECK_EQ_U64(test, chosen.caption_max_chars, 11);
    CHECK_EQ_U64(test, chosen.hashtag_max, 2);
    CHECK_EQ_U64(test, chosen.mention_max, 20);
    desc.caption_max_chars = 7;
    CHECK_EQ_U64(test, instagram_limits_from_desc(&desc).caption_max_chars, 7);
}

static void instagram_audit_common_refuse_code_map(ctest_t *test) {
    CHECK_EQ_U64(test, instagram_refuse_code(INSTAGRAM_REFUSE_NONE), 0);
    CHECK_EQ_U64(test, instagram_refuse_code(INSTAGRAM_REFUSE_BAD_SERVICE), 4);
    CHECK_EQ_U64(test, instagram_refuse_code(INSTAGRAM_REFUSE_UNSUPPORTED_OP), 1);
    CHECK_EQ_U64(test, instagram_refuse_code(INSTAGRAM_REFUSE_NO_IMAGE), 2);
    CHECK_EQ_U64(test, instagram_refuse_code(INSTAGRAM_REFUSE_BAD_IMAGE_URL), 2);
    CHECK_EQ_U64(test, instagram_refuse_code(INSTAGRAM_REFUSE_BAD_UTF8), 2);
    CHECK_EQ_U64(test, instagram_refuse_code(INSTAGRAM_REFUSE_CAPTION_TOO_LONG), 3);
    CHECK_EQ_U64(test, instagram_refuse_code(INSTAGRAM_REFUSE_TOO_MANY_HASHTAGS), 3);
    CHECK_EQ_U64(test, instagram_refuse_code(INSTAGRAM_REFUSE_TOO_MANY_MENTIONS), 3);
    CHECK_EQ_U64(test, instagram_refuse_code(INSTAGRAM_REFUSE_BAD_CONTAINER_ID), 4);
    CHECK_EQ_U64(test, instagram_refuse_code(INSTAGRAM_REFUSE_BODY_TOO_LONG), 3);
    CHECK_EQ_U64(test, instagram_refuse_code(INSTAGRAM_REFUSE_BAD_CONTENT), 2);
    CHECK_EQ_U64(test, instagram_refuse_code(INSTAGRAM_REFUSE_BAD_CHECK_PREFIX), 2);
    CHECK_EQ_U64(test, instagram_refuse_code(INSTAGRAM_REFUSE_BAD_CAROUSEL), 2);
    CHECK_EQ_U64(test, instagram_refuse_code(INSTAGRAM_REFUSE_TOO_MANY_IMAGES), 3);
    CHECK_EQ_U64(test, instagram_refuse_code(INSTAGRAM_REFUSE_STORY_NO_IMAGE), 5);
    CHECK_EQ_U64(test, instagram_refuse_code(INSTAGRAM_REFUSE_STORY_MANY_IMAGES), 6);
    CHECK_EQ_U64(test, instagram_refuse_code((instagram_refuse_reason)99), 2);
}

static void instagram_audit_common_https_url_rejects_bad_shapes(ctest_t *test) {
    size_t count = sizeof instagram_audit_common_bad_urls / sizeof instagram_audit_common_bad_urls[0];
    for (size_t index = 0; index < count; index++) {
        CHECK_EQ_U64(test, instagram_https_url_valid(
            core_str_from_cstr(instagram_audit_common_bad_urls[index])), 0);
    }
    CHECK_EQ_U64(test, instagram_https_url_valid((core_str_t){NULL, 0}), 0);
    CHECK_EQ_U64(test, instagram_https_url_valid(core_str_from_cstr("")), 0);
    CHECK_EQ_U64(test, instagram_https_url_valid(core_str_from_cstr("https://")), 0);
    CHECK_EQ_U64(test, instagram_https_url_valid(core_str_from_cstr("https://cdn.example.invalid/a")), 1);
}

static void instagram_audit_common_https_url_length_bounds(ctest_t *test) {
    static const char prefix[] = "https://example.invalid/";
    size_t prefix_len = sizeof prefix - 1u;
    size_t fill_len = INSTAGRAM_IMAGE_URL_MAX - prefix_len;
    memcpy(instagram_audit_common_url, prefix, prefix_len);
    memset(instagram_audit_common_url + prefix_len, 'a', fill_len);
    CHECK_EQ_U64(test, instagram_https_url_valid(
        (core_str_t){instagram_audit_common_url, INSTAGRAM_IMAGE_URL_MAX}), 1);
    instagram_audit_common_url[INSTAGRAM_IMAGE_URL_MAX] = 'a';
    CHECK_EQ_U64(test, instagram_https_url_valid(
        (core_str_t){instagram_audit_common_url, INSTAGRAM_IMAGE_URL_MAX + 1u}), 0);
}

static void instagram_audit_common_carousel_index_refusals(ctest_t *test) {
    instagram_call_record record;
    uint8_t index = 99;
    record = bench_make_record(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, "2");
    CHECK_EQ_U64(test, instagram_carousel_index(&record, &index), 1);
    CHECK_EQ_U64(test, index, 2);
    record = bench_make_record(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    CHECK_EQ_U64(test, instagram_carousel_index(&record, &index), 1);
    CHECK_EQ_U64(test, index, 0);
    record = bench_make_record(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, "12");
    CHECK_EQ_U64(test, instagram_carousel_index(&record, &index), 0);
    record = bench_make_record(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, "4");
    CHECK_EQ_U64(test, instagram_carousel_index(&record, &index), 0);
    record = bench_make_record(CHANNELS_OP_SEND, CHANNELS_STEP_SINGLE, "2");
    CHECK_EQ_U64(test, instagram_carousel_index(&record, &index), 0);
    record = bench_make_record(CHANNELS_OP_CHECK, CHANNELS_STEP_CONTAINER, "2");
    CHECK_EQ_U64(test, instagram_carousel_index(&record, &index), 0);
    CHECK_EQ_U64(test, instagram_carousel_index(NULL, &index), 0);
    CHECK_EQ_U64(test, instagram_carousel_index(&record, NULL), 0);
}

static void instagram_audit_common_carousel_call_classification(ctest_t *test) {
    instagram_call_record record = bench_make_record(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, "carousel");
    CHECK_EQ_U64(test, instagram_call_is_carousel_container(&record), 1);
    CHECK_EQ_U64(test, instagram_call_is_carousel_item(&record), 0);
    record = bench_make_record(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, "2");
    CHECK_EQ_U64(test, instagram_call_is_carousel_container(&record), 0);
    CHECK_EQ_U64(test, instagram_call_is_carousel_item(&record), 1);
    record = bench_make_record(CHANNELS_OP_SEND, CHANNELS_STEP_SINGLE, "carousel");
    CHECK_EQ_U64(test, instagram_call_is_carousel_container(&record), 0);
    CHECK_EQ_U64(test, instagram_call_is_carousel_item(&record), 0);
    record = bench_make_record(CHANNELS_OP_CHECK, CHANNELS_STEP_CONTAINER, "carousel");
    CHECK_EQ_U64(test, instagram_call_is_carousel_container(&record), 0);
    CHECK_EQ_U64(test, instagram_call_is_carousel_item(&record), 0);
    CHECK_EQ_U64(test, instagram_call_is_carousel_container(NULL), 0);
    CHECK_EQ_U64(test, instagram_call_is_carousel_item(NULL), 0);
}

static void instagram_audit_common_build_request_null_arguments(ctest_t *test) {
    outcall_go event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    instagram_request_dest dest;
    bench_init_view(&instagram_audit_common_view, bench_fake_image_url, "Caption");
    memset(&dest, 0, sizeof dest);
    dest.scratch = &instagram_audit_common_request.scratch;
    dest.fixed = &instagram_audit_common_request.fixed;
    dest.tail = instagram_audit_common_request.tail;
    dest.tail_cap = sizeof instagram_audit_common_request.tail;
    CHECK_EQ_U64(test, instagram_build_request(&instagram_audit_common_view, NULL, &event, NULL),
                 INSTAGRAM_REFUSE_BAD_CONTENT);
    dest.scratch = NULL;
    CHECK_EQ_U64(test, instagram_build_request(&instagram_audit_common_view, NULL, &event, &dest),
                 INSTAGRAM_REFUSE_BAD_CONTENT);
    dest.scratch = &instagram_audit_common_request.scratch;
    dest.fixed = NULL;
    CHECK_EQ_U64(test, instagram_build_request(&instagram_audit_common_view, NULL, &event, &dest),
                 INSTAGRAM_REFUSE_BAD_CONTENT);
    dest.fixed = &instagram_audit_common_request.fixed;
    CHECK_EQ_U64(test, instagram_build_request(&instagram_audit_common_view, NULL, NULL, &dest),
                 INSTAGRAM_REFUSE_BAD_SERVICE);
}

static void instagram_audit_common_build_request_tail_cap_refusal(ctest_t *test) {
    outcall_go event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    ev_head head = bench_make_head(CHANNELS_OUTCALL_GO, 42, 1769889600);
    bench_init_view(&instagram_audit_common_view, bench_fake_image_url, "Caption");
    memset(&instagram_audit_common_request.fixed, 0xA5, sizeof instagram_audit_common_request.fixed);
    memset(instagram_audit_common_request.tail, 0xA5, sizeof instagram_audit_common_request.tail);
    memset(&instagram_audit_common_request.dest, 0, sizeof instagram_audit_common_request.dest);
    instagram_audit_common_request.dest.scratch = &instagram_audit_common_request.scratch;
    instagram_audit_common_request.dest.fixed = &instagram_audit_common_request.fixed;
    instagram_audit_common_request.dest.tail = instagram_audit_common_request.tail;
    instagram_audit_common_request.dest.tail_cap = 0;
    instagram_audit_common_request.dest.tail_bytes = 777u;
    CHECK_EQ_U64(test, instagram_build_request(&instagram_audit_common_view, &head, &event,
                                               &instagram_audit_common_request.dest),
                 INSTAGRAM_REFUSE_BODY_TOO_LONG);
    CHECK_EQ_U64(test, instagram_audit_common_request.dest.tail_bytes, 777);
    CHECK_EQ_U64(test, instagram_audit_common_request.fixed.go_seq, 0xA5A5A5A5A5A5A5A5ULL);
    CHECK_EQ_U64(test, instagram_audit_common_request.fixed.body_bytes, 0xA5A5A5A5u);
    CHECK_EQ_U64(test, instagram_audit_common_tail_changes(
        instagram_audit_common_request.tail, sizeof instagram_audit_common_request.tail), 0);
}

static void instagram_audit_common_build_request_null_tail_refusal(ctest_t *test) {
    outcall_go event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    ev_head head = bench_make_head(CHANNELS_OUTCALL_GO, 42, 1769889600);
    bench_init_view(&instagram_audit_common_view, bench_fake_image_url, "Caption");
    memset(&instagram_audit_common_request.fixed, 0xA5, sizeof instagram_audit_common_request.fixed);
    memset(&instagram_audit_common_request.dest, 0, sizeof instagram_audit_common_request.dest);
    instagram_audit_common_request.dest.scratch = &instagram_audit_common_request.scratch;
    instagram_audit_common_request.dest.fixed = &instagram_audit_common_request.fixed;
    instagram_audit_common_request.dest.tail = NULL;
    instagram_audit_common_request.dest.tail_cap = sizeof instagram_audit_common_request.tail;
    instagram_audit_common_request.dest.tail_bytes = 777u;
    CHECK_EQ_U64(test, instagram_build_request(&instagram_audit_common_view, &head, &event,
                                               &instagram_audit_common_request.dest),
                 INSTAGRAM_REFUSE_BODY_TOO_LONG);
    CHECK_EQ_U64(test, instagram_audit_common_request.dest.tail_bytes, 777);
    CHECK_EQ_U64(test, instagram_audit_common_request.fixed.go_seq, 0xA5A5A5A5A5A5A5A5ULL);
    CHECK_EQ_U64(test, instagram_audit_common_request.fixed.body_bytes, 0xA5A5A5A5u);
}

static void instagram_audit_common_caption_bytes_over_max_refused(ctest_t *test) {
    outcall_go event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    memset(instagram_audit_common_caption, 'a', INSTAGRAM_CAPTION_BYTES_MAX + 1u);
    bench_init_view(&instagram_audit_common_view, bench_fake_image_url, NULL);
    instagram_audit_common_view.text = (core_str_t){
        instagram_audit_common_caption, INSTAGRAM_CAPTION_BYTES_MAX + 1u};
    instagram_audit_common_view.has_desc = 1u;
    instagram_audit_common_view.desc.caption_max_chars = 20000u;
    instagram_audit_common_request.carousel = NULL;
    CHECK_EQ_U64(test, bench_build(&instagram_audit_common_view, &event, &instagram_audit_common_request),
                 INSTAGRAM_REFUSE_CAPTION_TOO_LONG);
}

static void instagram_audit_common_build_into_null_work_refused(ctest_t *test) {
    outcall_go event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    instagram_refuse_reason reason = INSTAGRAM_REFUSE_NONE;
    bench_init_view(&instagram_audit_common_view, bench_fake_image_url, "Caption");
    CHECK_EQ_U64(test, instagram_req_build_into(NULL, &instagram_audit_common_view, &event, &reason), 0);
    CHECK_EQ_U64(test, reason, INSTAGRAM_REFUSE_BODY_TOO_LONG);
}

static void instagram_audit_common_carousel_five_images_refused(ctest_t *test) {
    outcall_go event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, "carousel");
    instagram_refuse_reason reason;
    bench_init_carousel_view(&instagram_audit_common_view, "Caption");
    instagram_audit_common_view.image_count = 5u;
    instagram_audit_common_request.carousel = NULL;
    memset(instagram_audit_common_request.tail, 0xA5, sizeof instagram_audit_common_request.tail);
    reason = bench_build(&instagram_audit_common_view, &event, &instagram_audit_common_request);
    CHECK_EQ_U64(test, reason, INSTAGRAM_REFUSE_TOO_MANY_IMAGES);
    CHECK_EQ_U64(test, instagram_refuse_code(reason), 3);
    CHECK_EQ_U64(test, instagram_audit_common_request.fixed.go_seq, 0);
    CHECK_EQ_U64(test, instagram_audit_common_request.dest.tail_bytes, 0);
    CHECK_EQ_U64(test, instagram_audit_common_tail_changes(
        instagram_audit_common_request.tail, sizeof instagram_audit_common_request.tail), 0);
}

static void instagram_audit_common_parse_iso_utc_refuses_impossible_dates(ctest_t *test) {
    static const char *const dates[4] = {
        "2023-02-29T20:05:00+0000",
        "2026-04-31T20:05:00+0000",
        "2026-02-29T20:05:00+0000",
        "2100-02-29T20:05:00+0000"
    };
    for (size_t index = 0; index < 4u; index++) {
        int64_t utc = 123;
        CHECK_EQ_U64(test, instagram_parse_iso_utc(core_str_from_cstr(dates[index]), &utc), 0);
        CHECK_EQ_I64(test, utc, 123);
    }
    int64_t valid_utc = 0;
    CHECK_EQ_U64(test, instagram_parse_iso_utc(
        core_str_from_cstr("2024-02-29T20:05:00+0000"), &valid_utc), 1);
}

CTEST_SUITE("instagram_audit_common",
            {"form_encode_refuses_null_and_overflow",
             instagram_audit_common_form_encode_refuses_null_and_overflow},
            {"measure_caption_invalid_and_null", instagram_audit_common_measure_caption_invalid_and_null},
            {"check_caption_refusals", instagram_audit_common_check_caption_refusals},
            {"limits_from_desc_overrides", instagram_audit_common_limits_from_desc_overrides},
            {"refuse_code_map", instagram_audit_common_refuse_code_map},
            {"https_url_rejects_bad_shapes", instagram_audit_common_https_url_rejects_bad_shapes},
            {"https_url_length_bounds", instagram_audit_common_https_url_length_bounds},
            {"carousel_index_refusals", instagram_audit_common_carousel_index_refusals},
            {"carousel_call_classification", instagram_audit_common_carousel_call_classification},
            {"build_request_null_arguments", instagram_audit_common_build_request_null_arguments},
            {"build_request_tail_cap_refusal", instagram_audit_common_build_request_tail_cap_refusal},
            {"build_request_null_tail_refusal", instagram_audit_common_build_request_null_tail_refusal},
            {"caption_bytes_over_max_refused", instagram_audit_common_caption_bytes_over_max_refused},
            {"build_into_null_work_refused", instagram_audit_common_build_into_null_work_refused},
            {"carousel_five_images_refused", instagram_audit_common_carousel_five_images_refused},
            {"parse_iso_utc_refuses_impossible_dates",
             instagram_audit_common_parse_iso_utc_refuses_impossible_dates})
