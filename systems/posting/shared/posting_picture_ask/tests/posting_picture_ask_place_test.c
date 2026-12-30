#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_picture_ask/posting_picture_ask.h"

enum { ASK_URL_ROOM = 1400 };

static posting_picture_place ask_place;
static char ask_url[ASK_URL_ROOM];

static core_str_t ask_text(const char *text) {
    return (core_str_t){text, strlen(text)};
}

static void ask_check_path(ctest_t *test, const char *url, uint64_t once, const char *path) {
    CHECK(test, posting_picture_ask_place(ask_text(url), once, &ask_place));
    CHECK_EQ_MEM(test, ask_place.path, ask_place.path_bytes, path, strlen(path));
}

static void t_picture_ask_place_plain(ctest_t *test) {
    ask_check_path(test, "https://store.example/a/b.jpg", 7u, "/a/b.jpg?once=7");
    CHECK_EQ_MEM(test, ask_place.host.ptr, ask_place.host.len, "store.example", 13u);
    ask_check_path(test, "https://store.example/", 0u, "/?once=0");
    ask_check_path(test, "https://store.example/a?s=1", UINT64_MAX, "/a?s=1&once=18446744073709551615");
}

static void ask_check_refused(ctest_t *test, const char *const *urls, size_t count) {
    for (size_t index = 0; index < count; index++) {
        CHECK(test, !posting_picture_ask_place(ask_text(urls[index]), 1u, &ask_place));
    }
}

static void t_picture_ask_place_refuses_the_shape(ctest_t *test) {
    static const char *const urls[] = {
        "", "https://", "http://store.example/a", "HTTPS://store.example/a", "https://store.example",
        "https:///a", "https://store.example?x=/a", "https://user@store.example/a", "https://store.example:8443/a",
    };
    ask_check_refused(test, urls, sizeof urls / sizeof urls[0]);
}

static void t_picture_ask_place_refuses_the_bytes(ctest_t *test) {
    static const char *const urls[] = {
        "https://store.example/a b",  "https://st ore.example/a",  "https://store.example/a\n", "https://store.example/\x01",
        "https://store.example/\x7f", "https://store.example/\x80", "https://store.example/a#b",
    };
    ask_check_refused(test, urls, sizeof urls / sizeof urls[0]);
    CHECK(test, !posting_picture_ask_place((core_str_t){"https://s/a\0b", 13u}, 1u, &ask_place));
}

static core_str_t ask_long(size_t host_bytes, size_t path_bytes) {
    size_t length = 8u + host_bytes + path_bytes;
    memcpy(ask_url, "https://", 8u);
    memset(ask_url + 8, 'h', host_bytes);
    memset(ask_url + 8 + host_bytes, 'p', path_bytes);
    ask_url[8u + host_bytes] = '/';
    return (core_str_t){ask_url, length};
}

static void t_picture_ask_place_host_limit(ctest_t *test) {
    CHECK(test, posting_picture_ask_place(ask_long(POSTING_PICTURE_ASK_HOST_MAX, 2u), 1u, &ask_place));
    CHECK_EQ_U64(test, ask_place.host.len, POSTING_PICTURE_ASK_HOST_MAX);
    CHECK(test, !posting_picture_ask_place(ask_long(POSTING_PICTURE_ASK_HOST_MAX + 1u, 2u), 1u, &ask_place));
}

static void t_picture_ask_place_path_limit(ctest_t *test) {
    size_t fits = POSTING_PICTURE_ASK_PATH_MAX - strlen("?once=1");
    CHECK(test, posting_picture_ask_place(ask_long(5u, fits), 1u, &ask_place));
    CHECK_EQ_U64(test, ask_place.path_bytes, POSTING_PICTURE_ASK_PATH_MAX);
    CHECK(test, memcmp(ask_place.path + fits, "?once=1", 7u) == 0);
    CHECK(test, !posting_picture_ask_place(ask_long(5u, fits + 1u), 1u, &ask_place));
    CHECK(test, !posting_picture_ask_place(ask_long(5u, fits), 10u, &ask_place));
    CHECK(test, !posting_picture_ask_place(ask_long(5u, POSTING_PICTURE_ASK_PATH_MAX + 1u), 1u, &ask_place));
}

CTEST_SUITE("posting_picture_ask_place",
            {"plain", t_picture_ask_place_plain},
            {"refuses_the_shape", t_picture_ask_place_refuses_the_shape},
            {"refuses_the_bytes", t_picture_ask_place_refuses_the_bytes},
            {"host_limit", t_picture_ask_place_host_limit},
            {"path_limit", t_picture_ask_place_path_limit})
