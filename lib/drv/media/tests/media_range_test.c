#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/media/tests/mediakit.h"

enum { SIZE = 1000 };

static media_span asked(const char *text, uint64_t total) {
    return media_range_apply(media_range_parse(mediakit_bytes(text), strlen(text)), total);
}

static void check_part(ctest_t *test, const char *text, uint64_t first, uint64_t bytes) {
    media_span span = asked(text, SIZE);
    CHECK_EQ_U64(test, span.reach, MEDIA_REACH_PART);
    CHECK_EQ_U64(test, span.first, first);
    CHECK_EQ_U64(test, span.bytes, bytes);
}

static void check_whole(ctest_t *test, const char *text) {
    media_span span = asked(text, SIZE);
    CHECK_EQ_U64(test, span.reach, MEDIA_REACH_WHOLE);
    CHECK_EQ_U64(test, span.first, 0);
    CHECK_EQ_U64(test, span.bytes, SIZE);
}

static void check_past(ctest_t *test, const char *text, uint64_t total) {
    media_span span = asked(text, total);
    CHECK_EQ_U64(test, span.reach, MEDIA_REACH_PAST);
    CHECK_EQ_U64(test, span.first, 0);
    CHECK_EQ_U64(test, span.bytes, 0);
}

static void t_a_range_at_the_start(ctest_t *test) {
    check_part(test, "bytes=0-1", 0, 2);
    check_part(test, "bytes=0-0", 0, 1);
    check_part(test, "Bytes=0-499", 0, 500);
    check_part(test, "bytes=0-", 0, SIZE);
}

static void t_a_range_in_the_middle(ctest_t *test) {
    check_part(test, "bytes=200-299", 200, 100);
    check_part(test, "bytes=500-500", 500, 1);
    check_part(test, "bytes=0200-0299", 200, 100);
}

static void t_a_range_at_the_end(ctest_t *test) {
    check_part(test, "bytes=999-999", 999, 1);
    check_part(test, "bytes=900-", 900, 100);
    check_part(test, "bytes=900-1000", 900, 100);
    check_part(test, "bytes=900-99999999999999999999999999", 900, 100);
    check_part(test, "bytes=-1", 999, 1);
    check_part(test, "bytes=-1000", 0, SIZE);
    check_part(test, "bytes=-1001", 0, SIZE);
    check_part(test, "bytes=-99999999999999999999999999", 0, SIZE);
}

static void t_a_range_past_the_end(ctest_t *test) {
    check_past(test, "bytes=1000-", SIZE);
    check_past(test, "bytes=1000-1001", SIZE);
    check_past(test, "bytes=18446744073709551615-", SIZE);
    check_past(test, "bytes=99999999999999999999999999-", SIZE);
    check_past(test, "bytes=-0", SIZE);
    check_past(test, "bytes=0-", 0);
    check_past(test, "bytes=-5", 0);
    check_past(test, "bytes=0-0", 0);
}

static void t_a_malformed_range_gets_the_whole(ctest_t *test) {
    static const char *const texts[] = {"", "bytes", "bytes=", "bytes=-", "bytes=--1", "bytes=5", "bytes=5-4", "bytes=a-b", "bytes=1-2x",
                                        "bytes=1-2-3", "bytes= 1-2", "bytes=1 -2", "bytes=1- 2", "items=0-1", "0-1", "bytes:0-1", "bytes=+1-2",
                                        "bytes=-5x", "bytes=0x1-2"};
    for (size_t index = 0; index < sizeof texts / sizeof texts[0]; index++) check_whole(test, texts[index]);
    CHECK_EQ_U64(test, media_range_parse(NULL, 9).form, MEDIA_RANGE_NONE);
}

static void t_several_ranges_get_the_whole(ctest_t *test) {
    check_whole(test, "bytes=0-1,5-6");
    check_whole(test, "bytes=0-1, 5-6");
    check_whole(test, "bytes=0-,-5");
    check_whole(test, "bytes=,0-1");
}

static media_range of_request(const char *target, const char *extra) {
    static media_request request;
    mediakit_head spec = mediakit_get(target);
    spec.extra = extra;
    if (mediakit_check(&spec, &request) != MEDIA_HEAD_ADMITTED) return (media_range){.form = MEDIA_RANGE_LAST, .last = UINT64_MAX};
    return request.range;
}

static void t_a_request_for_a_media_file_carries_its_range(ctest_t *test) {
    media_range range = of_request("/media/5", "Range: bytes=2-9\r\n");
    CHECK_EQ_U64(test, range.form, MEDIA_RANGE_FROM);
    CHECK_EQ_U64(test, range.first, 2);
    CHECK_EQ_U64(test, range.last, 9);
    range = of_request("/media/5", "range: bytes=-7\r\n");
    CHECK_EQ_U64(test, range.form, MEDIA_RANGE_LAST);
    CHECK_EQ_U64(test, range.last, 7);
    CHECK_EQ_U64(test, of_request("/media/5", NULL).form, MEDIA_RANGE_NONE);
}

static void t_other_requests_carry_no_range(ctest_t *test) {
    CHECK_EQ_U64(test, of_request("/media", "Range: bytes=2-9\r\n").form, MEDIA_RANGE_NONE);
    CHECK_EQ_U64(test, of_request("/media/app.js", "Range: bytes=2-9\r\n").form, MEDIA_RANGE_NONE);
    CHECK_EQ_U64(test, of_request("/media/export/5", "Range: bytes=2-9\r\n").form, MEDIA_RANGE_NONE);
    CHECK_EQ_U64(test, of_request("/media/5/original", "Range: bytes=2-9\r\n").form, MEDIA_RANGE_NONE);
}

static void t_a_repeated_or_conditional_range_is_left_out(ctest_t *test) {
    CHECK_EQ_U64(test, of_request("/media/5", "Range: bytes=2-9\r\nRange: bytes=2-9\r\n").form, MEDIA_RANGE_NONE);
    CHECK_EQ_U64(test, of_request("/media/5", "Range: bytes=2-9\r\nIf-Range: \"x\"\r\n").form, MEDIA_RANGE_NONE);
    CHECK_EQ_U64(test, of_request("/media/5", "If-Range: \"x\"\r\nIf-Range: \"x\"\r\nRange: bytes=2-9\r\n").form, MEDIA_RANGE_NONE);
}

CTEST_SUITE("media_range",
            {"a_range_at_the_start", t_a_range_at_the_start},
            {"a_range_in_the_middle", t_a_range_in_the_middle},
            {"a_range_at_the_end", t_a_range_at_the_end},
            {"a_range_past_the_end", t_a_range_past_the_end},
            {"a_malformed_range_gets_the_whole", t_a_malformed_range_gets_the_whole},
            {"several_ranges_get_the_whole", t_several_ranges_get_the_whole},
            {"a_request_for_a_media_file_carries_its_range", t_a_request_for_a_media_file_carries_its_range},
            {"other_requests_carry_no_range", t_other_requests_carry_no_range},
            {"a_repeated_or_conditional_range_is_left_out", t_a_repeated_or_conditional_range_is_left_out})
