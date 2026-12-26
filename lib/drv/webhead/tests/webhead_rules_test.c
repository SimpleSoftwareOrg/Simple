#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/webhead/webhead.h"

enum { WEBHEAD_TEXT_ROOM = 512 };

static char text[WEBHEAD_TEXT_ROOM];
static webhead_fields fields;

static bool webhead_lines(const char *first, const char *second) {
    int32_t len = snprintf(text, sizeof text, "GET / HTTP/1.1\r\n%s%s\r\n", first, second);
    const unsigned char *bytes = NULL;
    char *place = text;
    memcpy(&bytes, &place, sizeof bytes);
    return len > 0 && len < WEBHEAD_TEXT_ROOM && webhead_scan(bytes, (size_t)len, &fields) == 0;
}

static uint16_t webhead_single(const char *first, const char *second, bool reading) {
    if (!webhead_lines(first, second)) return 1;
    return webhead_single_check(&fields, reading);
}

static void t_webhead_a_repeated_field_is_not_single(ctest_t *test) {
    CHECK_EQ_U64(test, webhead_single("Origin: a\r\n", "Content-Length: 1\r\n", false), 0);
    CHECK_EQ_U64(test, webhead_single("Origin: a\r\n", "origin: a\r\n", true), 400);
    CHECK_EQ_U64(test, webhead_single("Content-Length: 1\r\n", "Content-Length: 1\r\n", false), 400);
    CHECK_EQ_U64(test, webhead_single("Cf-Access-Jwt-Assertion: a\r\n", "Cf-Access-Jwt-Assertion: b\r\n", true), 400);
    CHECK_EQ_U64(test, webhead_single("Sec-Fetch-Site: none\r\n", "Sec-Fetch-Site: none\r\n", false), 400);
    CHECK_EQ_U64(test, webhead_single("Sec-Fetch-Site: none\r\n", "Sec-Fetch-Site: none\r\n", true), 0);
    CHECK_EQ_U64(test, webhead_single("Range: a\r\n", "Range: a\r\n", false), 0);
    CHECK_EQ_U64(test, webhead_single("Host: a\r\n", "host: b\r\n", false), 0);
    CHECK(test, fields.field[WEBHEAD_FIELD_HOST].count == 2 && webhead_equal(fields.field[WEBHEAD_FIELD_HOST].value, core_str_from_cstr("a")));
    CHECK_EQ_U64(test, webhead_single("Transfer-Encoding: chunked\r\n", "", false), 400);
    CHECK_EQ_U64(test, webhead_single("Expect:\r\n", "", true), 400);
}

static uint16_t webhead_counted(const char *digits, size_t length_max, bool empty_allowed, size_t *length) {
    *length = 77;
    memset(&fields, 0, sizeof fields);
    fields.field[WEBHEAD_FIELD_LENGTH] = (webhead_field){.value = {.bytes = NULL, .len = strlen(digits)}, .count = 1};
    memcpy(&fields.field[WEBHEAD_FIELD_LENGTH].value.bytes, &digits, sizeof digits);
    return webhead_length_check(&fields, length_max, empty_allowed, length);
}

static void t_webhead_a_length_at_the_limit_passes_and_one_above_is_413(ctest_t *test) {
    size_t length = 0;
    CHECK_EQ_U64(test, webhead_counted("1024", 1024, false, &length), 0);
    CHECK_EQ_U64(test, length, 1024);
    CHECK_EQ_U64(test, webhead_counted("1025", 1024, false, &length), 413);
    CHECK_EQ_U64(test, length, 0);
    CHECK_EQ_U64(test, webhead_counted("5", 4, false, &length), 413);
    CHECK_EQ_U64(test, webhead_counted("99999999999999999999999999", SIZE_MAX, false, &length), 413);
}

static void t_webhead_a_length_that_is_not_plain_digits_is_400(ctest_t *test) {
    const char *const bad[] = {"", "01", "00", "-1", "9999x"};
    size_t length = 0;
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) {
        CHECK_EQ_U64(test, webhead_counted(bad[index], 1024, true, &length), 400);
        CHECK_EQ_U64(test, length, 0);
    }
}

static void t_webhead_an_empty_body_passes_only_when_the_caller_says(ctest_t *test) {
    size_t length = 0;
    CHECK_EQ_U64(test, webhead_counted("0", 1024, true, &length), 0);
    CHECK_EQ_U64(test, length, 0);
    CHECK_EQ_U64(test, webhead_counted("0", 1024, false, &length), 400);
}

static void t_webhead_a_length_must_come_exactly_once(ctest_t *test) {
    size_t length = 9;
    CHECK(test, webhead_lines("Content-Length: 5\r\n", "Content-Length: 900\r\n"));
    CHECK_EQ_U64(test, webhead_length_check(&fields, 1024, false, &length), 400);
    CHECK_EQ_U64(test, length, 0);
    CHECK(test, webhead_lines("", ""));
    CHECK_EQ_U64(test, webhead_length_check(&fields, 1024, true, &length), 400);
}

CTEST_SUITE("webhead_rules",
            {"a_repeated_field_is_not_single", t_webhead_a_repeated_field_is_not_single},
            {"a_length_at_the_limit_passes_and_one_above_is_413", t_webhead_a_length_at_the_limit_passes_and_one_above_is_413},
            {"a_length_that_is_not_plain_digits_is_400", t_webhead_a_length_that_is_not_plain_digits_is_400},
            {"an_empty_body_passes_only_when_the_caller_says", t_webhead_an_empty_body_passes_only_when_the_caller_says},
            {"a_length_must_come_exactly_once", t_webhead_a_length_must_come_exactly_once})
