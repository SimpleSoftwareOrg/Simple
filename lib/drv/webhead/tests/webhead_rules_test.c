#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/webhead/webhead.h"

enum { WEBHEAD_TEXT_ROOM = 512 };

static const char SITE[] = "https://page.example.com";
static char text[WEBHEAD_TEXT_ROOM];
static webhead_fields fields;

static bool webhead_lines(const char *first, const char *second) {
    int32_t len = snprintf(text, sizeof text, "GET / HTTP/1.1\r\n%s%s\r\n", first, second);
    const unsigned char *bytes = (const unsigned char *)"";
    char *place = text;
    memcpy(&bytes, &place, sizeof bytes);
    return len > 0 && len < WEBHEAD_TEXT_ROOM && webhead_scan(bytes, (size_t)len, &fields) == 0;
}

static bool webhead_reads(const char *first, const char *second, bool page_itself, bool site_optional) {
    webhead_reading asked = {.page_itself = page_itself, .site_optional = site_optional};
    return webhead_lines(first, second) && webhead_reading_ok(&fields, core_str_from_cstr(SITE), &asked);
}

static bool webhead_writes(const char *first, const char *second) {
    return webhead_lines(first, second) && webhead_writing_ok(&fields, core_str_from_cstr(SITE));
}

static bool webhead_single(const char *first, const char *second, bool reading) {
    return webhead_lines(first, second) && webhead_fields_single(&fields, reading);
}

static void t_webhead_writing_needs_origin_and_same_origin_fetch(ctest_t *test) {
    const char *origin = "Origin: https://page.example.com\r\n";
    CHECK(test, webhead_writes(origin, "Sec-Fetch-Site: same-origin\r\n"));
    CHECK(test, !webhead_writes(origin, "Sec-Fetch-Site: none\r\n"));
    CHECK(test, !webhead_writes(origin, "Sec-Fetch-Site: same-site\r\n"));
    CHECK(test, !webhead_writes(origin, "Sec-Fetch-Site: cross-site\r\n"));
    CHECK(test, !webhead_writes(origin, ""));
    CHECK(test, !webhead_writes("", "Sec-Fetch-Site: same-origin\r\n"));
    CHECK(test, !webhead_writes("Origin: https://other.example.org\r\n", "Sec-Fetch-Site: same-origin\r\n"));
    CHECK(test, !webhead_writes("Origin: https://page.example.com/\r\n", "Sec-Fetch-Site: same-origin\r\n"));
}

static void t_webhead_reading_takes_same_origin_or_typed(ctest_t *test) {
    CHECK(test, webhead_reads("Sec-Fetch-Site: same-origin\r\n", "", false, false));
    CHECK(test, webhead_reads("Sec-Fetch-Site: none\r\n", "", false, false));
    CHECK(test, !webhead_reads("Sec-Fetch-Site: elsewhere\r\n", "", true, true));
    CHECK(test, !webhead_reads("Sec-Fetch-Site: same-origin\r\n", "Sec-Fetch-Site: same-origin\r\n", true, true));
    CHECK(test, !webhead_reads("Origin: https://other.example.org\r\n", "Sec-Fetch-Site: same-origin\r\n", true, true));
}

static void t_webhead_only_the_page_is_read_from_another_site(ctest_t *test) {
    CHECK(test, webhead_reads("Sec-Fetch-Site: cross-site\r\n", "", true, false));
    CHECK(test, webhead_reads("Sec-Fetch-Site: same-site\r\n", "", true, false));
    CHECK(test, !webhead_reads("Sec-Fetch-Site: cross-site\r\n", "", false, true));
    CHECK(test, !webhead_reads("Sec-Fetch-Site: same-site\r\n", "", false, true));
}

static void t_webhead_a_missing_fetch_site_is_allowed_only_when_said(ctest_t *test) {
    CHECK(test, webhead_reads("", "", false, true));
    CHECK(test, !webhead_reads("", "", true, false));
}

static void t_webhead_a_repeated_field_is_not_single(ctest_t *test) {
    CHECK(test, webhead_single("Origin: a\r\n", "Content-Length: 1\r\n", false));
    CHECK(test, !webhead_single("Origin: a\r\n", "origin: a\r\n", true));
    CHECK(test, !webhead_single("Content-Length: 1\r\n", "Content-Length: 1\r\n", false));
    CHECK(test, !webhead_single("Cf-Access-Jwt-Assertion: a\r\n", "Cf-Access-Jwt-Assertion: b\r\n", true));
    CHECK(test, !webhead_single("Sec-Fetch-Site: none\r\n", "Sec-Fetch-Site: none\r\n", false));
    CHECK(test, webhead_single("Sec-Fetch-Site: none\r\n", "Sec-Fetch-Site: none\r\n", true));
    CHECK(test, webhead_single("Range: a\r\n", "Range: a\r\n", false));
    CHECK(test, !webhead_single("Transfer-Encoding: chunked\r\n", "", false));
    CHECK(test, !webhead_single("Expect:\r\n", "", true));
}

static uint16_t webhead_counted(const char *digits, size_t length_max, size_t *length) {
    webhead_bytes value = {.bytes = NULL, .len = strlen(digits)};
    memcpy(&value.bytes, &digits, sizeof value.bytes);
    return webhead_length(value, length_max, length);
}

static void t_webhead_a_length_at_the_limit_passes_and_one_above_is_413(ctest_t *test) {
    size_t length = 0;
    CHECK_EQ_U64(test, webhead_counted("1024", 1024, &length), 0);
    CHECK_EQ_U64(test, length, 1024);
    CHECK_EQ_U64(test, webhead_counted("1025", 1024, &length), 413);
    CHECK_EQ_U64(test, webhead_counted("5", 4, &length), 413);
    CHECK_EQ_U64(test, webhead_counted("99999999999999999999999999", SIZE_MAX, &length), 413);
    CHECK_EQ_U64(test, length, 1024);
}

static void t_webhead_a_length_that_is_not_plain_digits_is_400(ctest_t *test) {
    size_t length = 0;
    CHECK_EQ_U64(test, webhead_counted("", 1024, &length), 400);
    CHECK_EQ_U64(test, webhead_counted("0", 1024, &length), 400);
    CHECK_EQ_U64(test, webhead_counted("01", 1024, &length), 400);
    CHECK_EQ_U64(test, webhead_counted("-1", 1024, &length), 400);
    CHECK_EQ_U64(test, webhead_counted("9999x", 1024, &length), 400);
}

CTEST_SUITE("webhead_rules",
            {"writing_needs_origin_and_same_origin_fetch", t_webhead_writing_needs_origin_and_same_origin_fetch},
            {"reading_takes_same_origin_or_typed", t_webhead_reading_takes_same_origin_or_typed},
            {"only_the_page_is_read_from_another_site", t_webhead_only_the_page_is_read_from_another_site},
            {"a_missing_fetch_site_is_allowed_only_when_said", t_webhead_a_missing_fetch_site_is_allowed_only_when_said},
            {"a_repeated_field_is_not_single", t_webhead_a_repeated_field_is_not_single},
            {"a_length_at_the_limit_passes_and_one_above_is_413", t_webhead_a_length_at_the_limit_passes_and_one_above_is_413},
            {"a_length_that_is_not_plain_digits_is_400", t_webhead_a_length_that_is_not_plain_digits_is_400})
