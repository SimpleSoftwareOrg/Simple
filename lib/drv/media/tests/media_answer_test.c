#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/media/tests/mediakit.h"

static unsigned char out[2048];

static const char COMMON[] = "X-Content-Type-Options: nosniff\r\n"
                             "Cache-Control: private, no-store\r\n"
                             "Cross-Origin-Resource-Policy: same-origin\r\n"
                             "Referrer-Policy: no-referrer\r\n";

static void check_written(ctest_t *test, const media_answer *answer, const char *expected) {
    size_t written = media_answer_write(answer, out, sizeof out);
    CHECK_EQ_MEM(test, out, written, expected, strlen(expected));
}

static media_answer answer_of(media_answer_kind kind, uint16_t status, uint64_t body_bytes) {
    return (media_answer){.kind = kind, .type = MEDIA_TYPE_UNKNOWN, .allow = MEDIA_METHOD_OTHER, .status = status,
                          .closing = false, .body_bytes = body_bytes};
}

static void t_the_page_carries_its_policy(ctest_t *test) {
    media_answer answer = answer_of(MEDIA_ANSWER_PAGE, 200, 1234);
    static char expected[1024];
    strcpy(expected, "HTTP/1.1 200 OK\r\nContent-Type: text/html; charset=utf-8\r\n"
                     "Content-Security-Policy: default-src 'self'; script-src 'self'; object-src 'none'; base-uri 'none'; "
                     "frame-ancestors 'none'\r\nContent-Length: 1234\r\n");
    strcat(expected, COMMON);
    strcat(expected, "Connection: keep-alive\r\n\r\n");
    check_written(test, &answer, expected);
}

static void t_the_script_and_json_answers_allow_nothing(ctest_t *test) {
    media_answer answer = answer_of(MEDIA_ANSWER_SCRIPT, 200, 0);
    static char expected[1024];
    strcpy(expected, "HTTP/1.1 200 OK\r\nContent-Type: text/javascript; charset=utf-8\r\n"
                     "Content-Security-Policy: default-src 'none'; frame-ancestors 'none'\r\nContent-Length: 0\r\n");
    strcat(expected, COMMON);
    strcat(expected, "Connection: keep-alive\r\n\r\n");
    check_written(test, &answer, expected);
    answer = answer_of(MEDIA_ANSWER_JSON, 200, 18446744073709551615u);
    answer.closing = true;
    strcpy(expected, "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\n"
                     "Content-Security-Policy: default-src 'none'; frame-ancestors 'none'\r\nContent-Length: 18446744073709551615\r\n");
    strcat(expected, COMMON);
    strcat(expected, "Connection: close\r\n\r\n");
    check_written(test, &answer, expected);
}

static void t_images_are_inline_and_videos_attachments_in_a_sandbox(ctest_t *test) {
    static const char *const types[] = {"", "image/jpeg", "image/png", "image/webp", "video/mp4", "video/webm"};
    static char expected[1024];
    for (uint32_t type = MEDIA_TYPE_JPEG; type <= MEDIA_TYPE_WEBM; type++) {
        media_answer answer = answer_of(MEDIA_ANSWER_MEDIA, 200, 67108864);
        answer.type = type;
        strcpy(expected, "HTTP/1.1 200 OK\r\nContent-Type: ");
        strcat(expected, types[type]);
        strcat(expected, "\r\nContent-Security-Policy: default-src 'none'; sandbox\r\nContent-Disposition: ");
        strcat(expected, type >= MEDIA_TYPE_MP4 ? "attachment" : "inline");
        strcat(expected, "\r\nContent-Length: 67108864\r\n");
        strcat(expected, COMMON);
        strcat(expected, "Connection: keep-alive\r\n\r\n");
        check_written(test, &answer, expected);
    }
}

static void t_an_error_has_no_body_and_its_fixed_line(ctest_t *test) {
    static const uint16_t statuses[] = {400, 401, 403, 404, 409, 411, 413, 415, 431, 500, 507};
    static const char *const lines[] = {"400 Bad Request", "401 Unauthorized", "403 Forbidden", "404 Not Found", "409 Conflict",
                                        "411 Length Required", "413 Content Too Large", "415 Unsupported Media Type",
                                        "431 Request Header Fields Too Large", "500 Internal Server Error", "507 Insufficient Storage"};
    static char expected[1024];
    for (size_t index = 0; index < sizeof statuses / sizeof statuses[0]; index++) {
        media_answer answer = answer_of(MEDIA_ANSWER_ERROR, statuses[index], 0);
        answer.closing = true;
        strcpy(expected, "HTTP/1.1 ");
        strcat(expected, lines[index]);
        strcat(expected, "\r\nContent-Security-Policy: default-src 'none'; frame-ancestors 'none'\r\nContent-Length: 0\r\n");
        strcat(expected, COMMON);
        strcat(expected, "Connection: close\r\n\r\n");
        check_written(test, &answer, expected);
    }
}

static void t_a_405_names_the_allowed_method(ctest_t *test) {
    static const char *const words[] = {"", "GET", "POST", "PUT"};
    static char expected[1024];
    for (uint32_t method = MEDIA_METHOD_GET; method <= MEDIA_METHOD_PUT; method++) {
        media_answer answer = answer_of(MEDIA_ANSWER_ERROR, 405, 0);
        answer.allow = method;
        strcpy(expected, "HTTP/1.1 405 Method Not Allowed\r\n"
                         "Content-Security-Policy: default-src 'none'; frame-ancestors 'none'\r\nContent-Length: 0\r\n");
        strcat(expected, COMMON);
        strcat(expected, "Allow: ");
        strcat(expected, words[method]);
        strcat(expected, "\r\nConnection: keep-alive\r\n\r\n");
        check_written(test, &answer, expected);
    }
}

static void t_an_answer_that_does_not_hold_together_writes_nothing(ctest_t *test) {
    media_answer answer = answer_of(MEDIA_ANSWER_ERROR, 200, 0);
    CHECK_EQ_U64(test, media_answer_write(&answer, out, sizeof out), 0);
    answer = answer_of(MEDIA_ANSWER_PAGE, 404, 0);
    CHECK_EQ_U64(test, media_answer_write(&answer, out, sizeof out), 0);
    answer = answer_of(MEDIA_ANSWER_ERROR, 404, 1);
    CHECK_EQ_U64(test, media_answer_write(&answer, out, sizeof out), 0);
    answer = answer_of(MEDIA_ANSWER_ERROR, 418, 0);
    CHECK_EQ_U64(test, media_answer_write(&answer, out, sizeof out), 0);
    answer = answer_of(MEDIA_ANSWER_ERROR, 405, 0);
    CHECK_EQ_U64(test, media_answer_write(&answer, out, sizeof out), 0);
    answer = answer_of(MEDIA_ANSWER_ERROR, 404, 0);
    answer.allow = MEDIA_METHOD_GET;
    CHECK_EQ_U64(test, media_answer_write(&answer, out, sizeof out), 0);
    answer = answer_of(MEDIA_ANSWER_MEDIA, 200, 5);
    CHECK_EQ_U64(test, media_answer_write(&answer, out, sizeof out), 0);
    answer = answer_of(MEDIA_ANSWER_JSON, 200, 5);
    answer.type = MEDIA_TYPE_PNG;
    CHECK_EQ_U64(test, media_answer_write(&answer, out, sizeof out), 0);
    answer.type = 6;
    answer.kind = MEDIA_ANSWER_MEDIA;
    CHECK_EQ_U64(test, media_answer_write(&answer, out, sizeof out), 0);
    answer = answer_of(5, 200, 0);
    CHECK_EQ_U64(test, media_answer_write(&answer, out, sizeof out), 0);
    answer = answer_of(MEDIA_ANSWER_ERROR, 405, 0);
    answer.allow = 4;
    CHECK_EQ_U64(test, media_answer_write(&answer, out, sizeof out), 0);
}

static void t_a_small_buffer_or_null_writes_nothing(ctest_t *test) {
    media_answer answer = answer_of(MEDIA_ANSWER_ERROR, 404, 0);
    size_t whole = media_answer_write(&answer, out, sizeof out);
    CHECK(test, whole > 0);
    CHECK_EQ_U64(test, media_answer_write(&answer, out, whole), whole);
    CHECK_EQ_U64(test, media_answer_write(&answer, out, whole - 1), 0);
    CHECK_EQ_U64(test, media_answer_write(&answer, out, 10), 0);
    CHECK_EQ_U64(test, media_answer_write(&answer, NULL, sizeof out), 0);
    CHECK_EQ_U64(test, media_answer_write(NULL, out, sizeof out), 0);
}

CTEST_SUITE("media_answer",
            {"the_page_carries_its_policy", t_the_page_carries_its_policy},
            {"the_script_and_json_answers_allow_nothing", t_the_script_and_json_answers_allow_nothing},
            {"images_are_inline_and_videos_attachments_in_a_sandbox", t_images_are_inline_and_videos_attachments_in_a_sandbox},
            {"an_error_has_no_body_and_its_fixed_line", t_an_error_has_no_body_and_its_fixed_line},
            {"a_405_names_the_allowed_method", t_a_405_names_the_allowed_method},
            {"an_answer_that_does_not_hold_together_writes_nothing", t_an_answer_that_does_not_hold_together_writes_nothing},
            {"a_small_buffer_or_null_writes_nothing", t_a_small_buffer_or_null_writes_nothing})
