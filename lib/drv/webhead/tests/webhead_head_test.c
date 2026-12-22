#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/webhead/webhead.h"

enum { WEBHEAD_ROOM = 9000 };

static unsigned char head[WEBHEAD_ROOM];
static webhead_fields fields;

static size_t webhead_place(const char *text) {
    size_t len = strlen(text);
    memcpy(head, text, len);
    return len;
}

static uint16_t webhead_scanned(const char *text) {
    size_t len = webhead_place(text);
    size_t end = 0;
    if (webhead_end(head, len, &end) != WEBHEAD_END_FOUND) return 0;
    if (webhead_scan(head, end, &fields) == 0) return 200;
    return fields.method.len == 0 && fields.field[WEBHEAD_FIELD_ORIGIN].count == 0 ? 400 : 1;
}

static size_t webhead_padded(size_t total) {
    static const char LEAD[] = "GET / HTTP/1.1\r\nX-Pad: ";
    size_t lead = sizeof LEAD - 1u;
    memcpy(head, LEAD, lead);
    memset(head + lead, 'p', total - lead - 4u);
    memcpy(head + total - 4u, "\r\n\r\n", 4u);
    return total;
}

static bool webhead_all_zero(size_t len) {
    for (size_t index = 0; index < len; index++) {
        if (head[index] != 0) return false;
    }
    return true;
}

static void t_webhead_the_line_and_known_fields_are_found(ctest_t *test) {
    CHECK_EQ_U64(test, webhead_scanned("PUT /keys/3 HTTP/1.1\r\noRiGiN:  a b \r\nOrigin: c\r\nX-Other: 1\r\n\r\n"), 200);
    CHECK(test, webhead_equal(fields.method, core_str_from_cstr("PUT")));
    CHECK(test, webhead_equal(fields.target, core_str_from_cstr("/keys/3")));
    CHECK(test, webhead_equal(fields.field[WEBHEAD_FIELD_ORIGIN].value, core_str_from_cstr("a b")));
    CHECK_EQ_U64(test, fields.field[WEBHEAD_FIELD_ORIGIN].count, 2);
    CHECK_EQ_U64(test, fields.field[WEBHEAD_FIELD_TOKEN].count, 0);
}

static void t_webhead_a_broken_line_is_400(ctest_t *test) {
    CHECK_EQ_U64(test, webhead_scanned("GET / HTTP/1.0\r\n\r\n"), 400);
    CHECK_EQ_U64(test, webhead_scanned("GET  / HTTP/1.1\r\n\r\n"), 400);
    CHECK_EQ_U64(test, webhead_scanned("GET HTTP/1.1\r\n\r\n"), 400);
    CHECK_EQ_U64(test, webhead_scanned(" / HTTP/1.1\r\n\r\n"), 400);
    CHECK_EQ_U64(test, webhead_scanned("GET / HTTP/1.1\r\nNoColon\r\n\r\n"), 400);
    CHECK_EQ_U64(test, webhead_scanned("GET / HTTP/1.1\r\nName : v\r\n\r\n"), 400);
    CHECK_EQ_U64(test, webhead_scanned("GET / HTTP/1.1\r\n folded\r\n\r\n"), 400);
    CHECK_EQ_U64(test, webhead_scanned("GET / HTTP/1.1\r\nName: a\001b\r\n\r\n"), 400);
    CHECK_EQ_U64(test, webhead_scanned("GET / HTTP/1.1\r\nName: a\rb\r\n\r\n"), 400);
    CHECK_EQ_U64(test, webhead_scanned("GET / HTTP/1.1\r\nOrigin: a\r\nNoColon\r\n\r\n"), 400);
}

static void t_webhead_exact_and_folded_comparison_differ(ctest_t *test) {
    webhead_bytes word = {.bytes = head, .len = webhead_place("Same-Origin")};
    CHECK(test, !webhead_equal(word, core_str_from_cstr("same-origin")));
    CHECK(test, webhead_equal_folded(word, core_str_from_cstr("same-origin")));
    CHECK(test, !webhead_equal_folded(word, core_str_from_cstr("same-origi")));
    CHECK(test, !webhead_equal_folded(word, core_str_from_cstr("same-originx")));
}

static void t_webhead_a_head_of_8192_bytes_is_found(ctest_t *test) {
    size_t end = 0;
    size_t len = webhead_padded(8192);
    CHECK_EQ_U64(test, webhead_end(head, len, &end), WEBHEAD_END_FOUND);
    CHECK_EQ_U64(test, end, 8192);
    CHECK_EQ_U64(test, webhead_scan(head, end, &fields), 0);
    CHECK_EQ_U64(test, webhead_end(head, 8191, &end), WEBHEAD_END_MORE);
    CHECK(test, head[0] == 'G');
}

static void t_webhead_a_head_of_8193_bytes_is_oversize_and_zeroed(ctest_t *test) {
    size_t end = 0;
    size_t len = webhead_padded(8193);
    end = 5;
    CHECK_EQ_U64(test, webhead_end(head, len, &end), WEBHEAD_END_OVERSIZE);
    CHECK_EQ_U64(test, end, 0);
    CHECK(test, webhead_all_zero(len));
    CHECK_EQ_U64(test, WEBHEAD_BYTES_MAX, 8192);
}

static void t_webhead_wipe_zeroes_head_and_result(ctest_t *test) {
    static edgetoken_result_t result;
    size_t len = webhead_padded(64);
    memset(&result, 7, sizeof result);
    webhead_wipe(head, len, &result);
    CHECK(test, webhead_all_zero(len));
    CHECK_EQ_U64(test, result.email_len, 0);
    CHECK_EQ_U64(test, result.email[0], 0);
    CHECK_EQ_U64(test, result.client_id[0], 0);
}

CTEST_SUITE("webhead_head",
            {"the_line_and_known_fields_are_found", t_webhead_the_line_and_known_fields_are_found},
            {"a_broken_line_is_400", t_webhead_a_broken_line_is_400},
            {"exact_and_folded_comparison_differ", t_webhead_exact_and_folded_comparison_differ},
            {"a_head_of_8192_bytes_is_found", t_webhead_a_head_of_8192_bytes_is_found},
            {"a_head_of_8193_bytes_is_oversize_and_zeroed", t_webhead_a_head_of_8193_bytes_is_oversize_and_zeroed},
            {"wipe_zeroes_head_and_result", t_webhead_wipe_zeroes_head_and_result})
