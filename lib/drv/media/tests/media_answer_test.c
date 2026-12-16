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
                     "Content-Security-Policy: default-src 'none'; script-src 'self'; connect-src 'self'; img-src 'self'; "
                     "media-src 'self'; base-uri 'none'; form-action 'none'; frame-ancestors 'none'\r\nContent-Length: 1234\r\n");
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

static void t_pictures_and_videos_are_shown_and_an_export_is_a_download(ctest_t *test) {
    static const char *const types[] = {"", "image/jpeg", "image/png", "image/webp", "video/mp4", "video/webm",
                                        "text/plain; charset=utf-8", "video/quicktime"};
    static const char *const names[] = {"", "media-4294967295.jpg", "media-4294967295.png", "media-4294967295.webp",
                                        "media-4294967295.mp4", "media-4294967295.webm", "export-4294967295.txt", "media-4294967295.mov"};
    static char expected[1024];
    for (uint32_t type = MEDIA_TYPE_JPEG; type <= MEDIA_TYPE_QUICKTIME; type++) {
        media_answer answer = answer_of(MEDIA_ANSWER_MEDIA, 200, 67108864);
        answer.type = type;
        answer.number = UINT32_MAX;
        strcpy(expected, "HTTP/1.1 200 OK\r\nContent-Type: ");
        strcat(expected, types[type]);
        strcat(expected, "\r\nContent-Security-Policy: default-src 'none'; sandbox\r\nContent-Disposition: ");
        strcat(expected, type == MEDIA_TYPE_MARKDOWN ? "attachment; filename=\"" : "inline; filename=\"");
        strcat(expected, names[type]);
        strcat(expected, "\"\r\nAccept-Ranges: ");
        strcat(expected, type == MEDIA_TYPE_MARKDOWN ? "none" : "bytes");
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

static media_answer part_of(uint64_t first, uint64_t bytes, uint64_t total) {
    media_answer answer = answer_of(MEDIA_ANSWER_MEDIA, 206, bytes);
    answer.type = MEDIA_TYPE_MP4;
    answer.number = 7;
    answer.first = first;
    answer.total = total;
    return answer;
}

static void check_content_range(ctest_t *test, const media_answer *answer, const char *range_line) {
    static char expected[1024];
    strcpy(expected, "HTTP/1.1 206 Partial Content\r\nContent-Type: video/mp4\r\n"
                     "Content-Security-Policy: default-src 'none'; sandbox\r\n"
                     "Content-Disposition: inline; filename=\"media-7.mp4\"\r\nAccept-Ranges: bytes\r\n");
    strcat(expected, range_line);
    strcat(expected, COMMON);
    strcat(expected, "Connection: keep-alive\r\n\r\n");
    check_written(test, answer, expected);
}

static void t_a_part_says_where_it_lies(ctest_t *test) {
    media_answer answer = part_of(0, 2, 67108864);
    check_content_range(test, &answer, "Content-Range: bytes 0-1/67108864\r\nContent-Length: 2\r\n");
    answer = part_of(500, 100, 1000);
    check_content_range(test, &answer, "Content-Range: bytes 500-599/1000\r\nContent-Length: 100\r\n");
    answer = part_of(999, 1, 1000);
    check_content_range(test, &answer, "Content-Range: bytes 999-999/1000\r\nContent-Length: 1\r\n");
}

static void t_a_range_past_the_end_names_the_length(ctest_t *test) {
    media_answer answer = answer_of(MEDIA_ANSWER_ERROR, 416, 0);
    static char expected[1024];
    answer.total = 1000;
    strcpy(expected, "HTTP/1.1 416 Range Not Satisfiable\r\n"
                     "Content-Security-Policy: default-src 'none'; frame-ancestors 'none'\r\nContent-Range: bytes */1000\r\n"
                     "Content-Length: 0\r\n");
    strcat(expected, COMMON);
    strcat(expected, "Connection: keep-alive\r\n\r\n");
    check_written(test, &answer, expected);
}

static void check_unsound(ctest_t *test, media_answer answer) {
    CHECK_EQ_U64(test, media_answer_write(&answer, out, sizeof out), 0);
}

static void t_a_range_that_does_not_fit_writes_nothing(ctest_t *test) {
    media_answer answer = part_of(0, 5, 1000);
    check_unsound(test, part_of(1000, 1, 1000));
    check_unsound(test, part_of(999, 2, 1000));
    check_unsound(test, part_of(0, 0, 1000));
    check_unsound(test, part_of(0, 5, 0));
    check_unsound(test, part_of(UINT64_MAX, UINT64_MAX, UINT64_MAX));
    answer.type = MEDIA_TYPE_MARKDOWN;
    check_unsound(test, answer);
    answer = part_of(0, 5, 1000);
    answer.status = 200;
    check_unsound(test, answer);
    check_unsound(test, answer_of(MEDIA_ANSWER_ERROR, 416, 0));
    check_unsound(test, answer_of(MEDIA_ANSWER_ERROR, 206, 0));
    check_unsound(test, answer_of(MEDIA_ANSWER_JSON, 206, 5));
    answer = answer_of(MEDIA_ANSWER_ERROR, 404, 0);
    answer.total = 1000;
    check_unsound(test, answer);
}

static void check_retry(ctest_t *test, uint16_t status, const char *line, const char *seconds) {
    media_answer answer = answer_of(MEDIA_ANSWER_ERROR, status, 0);
    static char expected[1024];
    strcpy(expected, line);
    strcat(expected, "Content-Security-Policy: default-src 'none'; frame-ancestors 'none'\r\nRetry-After: ");
    strcat(expected, seconds);
    strcat(expected, "\r\nContent-Length: 0\r\n");
    strcat(expected, COMMON);
    strcat(expected, "Connection: keep-alive\r\n\r\n");
    check_written(test, &answer, expected);
}

static void t_a_refusal_for_now_says_when_to_try_again(ctest_t *test) {
    check_retry(test, 503, "HTTP/1.1 503 Service Unavailable\r\n", "2");
    check_retry(test, 429, "HTTP/1.1 429 Too Many Requests\r\n", "60");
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
    answer = answer_of(5, 200, 0);
    CHECK_EQ_U64(test, media_answer_write(&answer, out, sizeof out), 0);
    answer = answer_of(MEDIA_ANSWER_ERROR, 405, 0);
    answer.allow = 4;
    CHECK_EQ_U64(test, media_answer_write(&answer, out, sizeof out), 0);
}

static void t_a_type_and_a_number_belong_to_a_file(ctest_t *test) {
    media_answer answer = answer_of(MEDIA_ANSWER_MEDIA, 200, 5);
    CHECK_EQ_U64(test, media_answer_write(&answer, out, sizeof out), 0);
    answer = answer_of(MEDIA_ANSWER_JSON, 200, 5);
    answer.type = MEDIA_TYPE_PNG;
    CHECK_EQ_U64(test, media_answer_write(&answer, out, sizeof out), 0);
    answer.type = MEDIA_TYPE_QUICKTIME + 1;
    answer.kind = MEDIA_ANSWER_MEDIA;
    answer.number = 1;
    CHECK_EQ_U64(test, media_answer_write(&answer, out, sizeof out), 0);
    answer.type = MEDIA_TYPE_PNG;
    answer.number = 0;
    CHECK_EQ_U64(test, media_answer_write(&answer, out, sizeof out), 0);
    answer = answer_of(MEDIA_ANSWER_ERROR, 404, 0);
    answer.number = 1;
    CHECK_EQ_U64(test, media_answer_write(&answer, out, sizeof out), 0);
}

static void t_an_original_is_a_whole_file_to_save(ctest_t *test) {
    media_answer answer = answer_of(MEDIA_ANSWER_MEDIA, 200, 5);
    answer.type = MEDIA_TYPE_JPEG;
    answer.number = 7;
    answer.original = true;
    out[media_answer_write(&answer, out, sizeof out - 1u)] = 0;
    CHECK(test, strstr((const char *)out, "Content-Disposition: attachment; filename=\"media-7.jpg\"\r\n") != NULL);
    CHECK(test, strstr((const char *)out, "Accept-Ranges: none\r\n") != NULL);
    CHECK(test, strstr((const char *)out, "Content-Type: image/jpeg\r\n") != NULL);
    answer.status = MEDIA_STATUS_PART;
    answer.total = 9;
    CHECK_EQ_U64(test, media_answer_write(&answer, out, sizeof out), 0);
    answer = answer_of(MEDIA_ANSWER_ERROR, 404, 0);
    answer.original = true;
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
            {"pictures_and_videos_are_shown_and_an_export_is_a_download",
             t_pictures_and_videos_are_shown_and_an_export_is_a_download},
            {"a_part_says_where_it_lies", t_a_part_says_where_it_lies},
            {"a_range_past_the_end_names_the_length", t_a_range_past_the_end_names_the_length},
            {"a_range_that_does_not_fit_writes_nothing", t_a_range_that_does_not_fit_writes_nothing},
            {"a_refusal_for_now_says_when_to_try_again", t_a_refusal_for_now_says_when_to_try_again},
            {"an_error_has_no_body_and_its_fixed_line", t_an_error_has_no_body_and_its_fixed_line},
            {"a_405_names_the_allowed_method", t_a_405_names_the_allowed_method},
            {"an_answer_that_does_not_hold_together_writes_nothing", t_an_answer_that_does_not_hold_together_writes_nothing},
            {"a_type_and_a_number_belong_to_a_file", t_a_type_and_a_number_belong_to_a_file},
            {"an_original_is_a_whole_file_to_save", t_an_original_is_a_whole_file_to_save},
            {"a_small_buffer_or_null_writes_nothing", t_a_small_buffer_or_null_writes_nothing})
