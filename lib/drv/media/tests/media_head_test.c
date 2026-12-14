#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/media/tests/mediakit.h"

static unsigned char built[MEDIAKIT_HEAD_ROOM];
static char pad_line[MEDIAKIT_HEAD_ROOM];

static size_t padded_head(size_t total) {
    mediakit_head spec = mediakit_get("/media");
    size_t base;
    strcpy(pad_line, "X-Pad: \r\n");
    spec.extra = pad_line;
    base = mediakit_build(&spec, built, sizeof built);
    memset(pad_line + 7, 'p', total - base);
    strcpy(pad_line + 7 + (total - base), "\r\n");
    return mediakit_build(&spec, built, sizeof built);
}

static uint16_t raw_status(const char *text) {
    media_request request;
    if (mediakit_check_bytes(mediakit_bytes(text), strlen(text), MEDIAKIT_NOW, &request) == MEDIA_HEAD_NEED_MORE) return 0;
    return request.status;
}

static uint16_t with_request_line(const char *line) {
    static char text[MEDIAKIT_HEAD_ROOM];
    mediakit_head spec = mediakit_get("/media");
    size_t len = mediakit_build(&spec, built, sizeof built);
    size_t skipped = 0;
    while (skipped < len && built[skipped] != '\n') skipped++;
    skipped++;
    strcpy(text, line);
    memcpy(text + strlen(line), built + skipped, len - skipped);
    text[strlen(line) + len - skipped] = '\0';
    return raw_status(text);
}

static uint16_t with_extra(const char *extra) {
    mediakit_head spec = mediakit_get("/media");
    spec.extra = extra;
    return mediakit_status(&spec);
}

static void t_a_whole_get_is_admitted(ctest_t *test) {
    mediakit_head spec = mediakit_get("/media");
    media_request request;
    size_t len = mediakit_build(&spec, built, sizeof built);
    CHECK_EQ_U64(test, mediakit_check_bytes(built, len, MEDIAKIT_NOW, &request), MEDIA_HEAD_ADMITTED);
    CHECK_EQ_U64(test, request.status, 200);
    CHECK_EQ_U64(test, request.path.route, MEDIA_ROUTE_PAGE);
    CHECK_EQ_U64(test, request.method, MEDIA_METHOD_GET);
    CHECK_EQ_U64(test, request.head_bytes, len);
    CHECK_EQ_U64(test, request.body_bytes, 0);
}

static void t_a_head_without_its_blank_line_needs_more(ctest_t *test) {
    mediakit_head spec = mediakit_get("/media");
    media_request request;
    size_t len = mediakit_build(&spec, built, sizeof built);
    for (size_t cut = 0; cut < len; cut++) {
        CHECK_EQ_U64(test, mediakit_check_bytes(built, cut, MEDIAKIT_NOW, &request), MEDIA_HEAD_NEED_MORE);
        CHECK_EQ_U64(test, request.status, 0);
    }
}

static void t_a_head_of_8192_bytes_is_admitted_and_8193_is_431(ctest_t *test) {
    media_request request;
    CHECK_EQ_U64(test, padded_head(8192), 8192);
    CHECK_EQ_U64(test, mediakit_check_bytes(built, 8192, MEDIAKIT_NOW, &request), MEDIA_HEAD_ADMITTED);
    CHECK_EQ_U64(test, request.head_bytes, 8192);
    CHECK_EQ_U64(test, padded_head(8193), 8193);
    CHECK_EQ_U64(test, mediakit_check_bytes(built, 8193, MEDIAKIT_NOW, &request), MEDIA_HEAD_REFUSED);
    CHECK_EQ_U64(test, request.status, 431);
}

static void t_8192_bytes_without_a_blank_line_are_431_and_8191_need_more(ctest_t *test) {
    media_request request;
    memset(built, 'a', sizeof built);
    CHECK_EQ_U64(test, mediakit_check_bytes(built, 8191, MEDIAKIT_NOW, &request), MEDIA_HEAD_NEED_MORE);
    CHECK_EQ_U64(test, mediakit_check_bytes(built, 8192, MEDIAKIT_NOW, &request), MEDIA_HEAD_REFUSED);
    CHECK_EQ_U64(test, request.status, 431);
    CHECK_EQ_U64(test, mediakit_check_bytes(built, 9000, MEDIAKIT_NOW, &request), MEDIA_HEAD_REFUSED);
    CHECK_EQ_U64(test, request.status, 431);
}

static void t_the_head_ends_at_the_first_blank_line(ctest_t *test) {
    mediakit_head spec = mediakit_put("/media/9/0", "5");
    media_request request;
    size_t len = mediakit_build(&spec, built, sizeof built);
    memcpy(built + len, "\r\n\r\nab", 6);
    CHECK_EQ_U64(test, mediakit_check_bytes(built, len + 6, MEDIAKIT_NOW, &request), MEDIA_HEAD_ADMITTED);
    CHECK_EQ_U64(test, request.head_bytes, len);
    CHECK_EQ_U64(test, request.body_bytes, 5);
}

static void t_a_broken_request_line_is_400(ctest_t *test) {
    CHECK_EQ_U64(test, with_request_line("GET /media HTTP/1.1\r\n"), 200);
    CHECK_EQ_U64(test, with_request_line("GET /media HTTP/1.0\r\n"), 400);
    CHECK_EQ_U64(test, with_request_line("GET /media HTTP/2.0\r\n"), 400);
    CHECK_EQ_U64(test, with_request_line("GET /media http/1.1\r\n"), 400);
    CHECK_EQ_U64(test, with_request_line("GET  /media HTTP/1.1\r\n"), 400);
    CHECK_EQ_U64(test, with_request_line("GET /media  HTTP/1.1\r\n"), 400);
    CHECK_EQ_U64(test, with_request_line("GET /media HTTP/1.1 \r\n"), 400);
    CHECK_EQ_U64(test, with_request_line(" GET /media HTTP/1.1\r\n"), 400);
    CHECK_EQ_U64(test, with_request_line("GET /media\r\n"), 400);
    CHECK_EQ_U64(test, with_request_line("GET\r\n"), 400);
    CHECK_EQ_U64(test, with_request_line("GET /media HTTP/1.1\n"), 400);
    CHECK_EQ_U64(test, with_request_line("GET /me\x01dia HTTP/1.1\r\n"), 400);
    CHECK_EQ_U64(test, with_request_line("GET /m\x80 HTTP/1.1\r\n"), 400);
    CHECK_EQ_U64(test, with_request_line("G(T /media HTTP/1.1\r\n"), 400);
    CHECK_EQ_U64(test, with_request_line("GET /media HTTP/1.11\r\n"), 400);
}

static void t_an_empty_head_is_400(ctest_t *test) {
    CHECK_EQ_U64(test, raw_status("\r\n\r\n"), 400);
    CHECK_EQ_U64(test, raw_status("\r\nGET /media HTTP/1.1\r\n\r\n"), 400);
}

static void t_a_broken_header_line_is_400(ctest_t *test) {
    CHECK_EQ_U64(test, with_extra("X-Good: fine value\t \r\n"), 200);
    CHECK_EQ_U64(test, with_extra("X-Bad : value\r\n"), 400);
    CHECK_EQ_U64(test, with_extra(" X-Fold: value\r\n"), 400);
    CHECK_EQ_U64(test, with_extra("\tcontinued\r\n"), 400);
    CHECK_EQ_U64(test, with_extra("X-No-Colon value\r\n"), 400);
    CHECK_EQ_U64(test, with_extra(": no name\r\n"), 400);
    CHECK_EQ_U64(test, with_extra("X(Bad): value\r\n"), 400);
    CHECK_EQ_U64(test, with_extra("X-Bare: a\nb\r\n"), 400);
    CHECK_EQ_U64(test, with_extra("X-Bare: a\rb\r\n"), 400);
    CHECK_EQ_U64(test, with_extra("X-Ctl: a\x01" "b\r\n"), 400);
    CHECK_EQ_U64(test, with_extra("X-Del: a\x7f" "b\r\n"), 400);
    CHECK_EQ_U64(test, with_extra("X-High: caf\xc3\xa9\r\n"), 200);
    CHECK_EQ_U64(test, with_extra("X-Empty:\r\n"), 200);
}

static void t_header_names_match_in_any_case(ctest_t *test) {
    mediakit_head spec = mediakit_get("/media");
    spec.token = NULL;
    strcpy(pad_line, "CF-ACCESS-JWT-ASSERTION: ");
    strcat(pad_line, mediakit_email_token);
    strcat(pad_line, "\r\n");
    spec.extra = pad_line;
    CHECK_EQ_U64(test, mediakit_status(&spec), 200);
    spec.extra = NULL;
    CHECK_EQ_U64(test, mediakit_status(&spec), 401);
    CHECK_EQ_U64(test, with_extra("TRANSFER-ENCODING: chunked\r\n"), 400);
    CHECK_EQ_U64(test, with_extra("expect: 100-continue\r\n"), 400);
    CHECK_EQ_U64(test, with_extra("ORIGIN: https://media.example.com\r\n"), 400);
}

CTEST_SUITE("media_head",
            {"a_whole_get_is_admitted", t_a_whole_get_is_admitted},
            {"a_head_without_its_blank_line_needs_more", t_a_head_without_its_blank_line_needs_more},
            {"a_head_of_8192_bytes_is_admitted_and_8193_is_431", t_a_head_of_8192_bytes_is_admitted_and_8193_is_431},
            {"8192_bytes_without_a_blank_line_are_431_and_8191_need_more",
             t_8192_bytes_without_a_blank_line_are_431_and_8191_need_more},
            {"the_head_ends_at_the_first_blank_line", t_the_head_ends_at_the_first_blank_line},
            {"a_broken_request_line_is_400", t_a_broken_request_line_is_400},
            {"an_empty_head_is_400", t_an_empty_head_is_400},
            {"a_broken_header_line_is_400", t_a_broken_header_line_is_400},
            {"header_names_match_in_any_case", t_header_names_match_in_any_case})
