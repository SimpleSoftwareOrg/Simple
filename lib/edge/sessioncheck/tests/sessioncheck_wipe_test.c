#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/edge/sessioncheck/tests/sessioncheck_kit.h"

typedef struct stored {
    unsigned char bytes[SESSIONCHECK_KIT_ROOM + 1];
    size_t len;
} stored;

static stored request_now;

static void store_wiped(const char *pattern) {
    char text[SESSIONCHECK_KIT_ROOM];
    request_now.len = sessioncheck_kit_fill(pattern, text);
    memset(request_now.bytes, 'z', sizeof request_now.bytes);
    memcpy(request_now.bytes, text, request_now.len);
    sessioncheck_wipe(request_now.bytes, request_now.len);
}

static bool holds(const char *word) {
    size_t len = strlen(word);
    for (size_t place = 0; place + len <= request_now.len; place++) {
        if (memcmp(request_now.bytes + place, word, len) == 0) {
            return true;
        }
    }
    return false;
}

static void check_gone(ctest_t *test, const char *pattern) {
    store_wiped(pattern);
    CHECK(test, !holds(sessioncheck_kit_signs_anna));
    CHECK(test, !holds(sessioncheck_kit_signs_boris));
    CHECK(test, request_now.bytes[request_now.len] == 'z');
}

static void the_stored_request_has_no_cookie(ctest_t *test) {
    check_gone(test, "POST /mcp HTTP/1.1\r\nHost: factory.example\r\nCookie: $\r\nContent-Length: 2\r\n\r\n{}");
    check_gone(test, "POST /mcp HTTP/1.1\r\nHost: factory.example\r\ncookie:a=b; $ ; c=d\r\nContent-Length: 2\r\n\r\n{}");
    check_gone(test, "POST /mcp HTTP/1.1\r\nHost: factory.example\r\nCookie: __Host-door = @\r\nContent-Length: 2\r\n\r\n{}");
    check_gone(test, "POST /mcp HTTP/1.1\r\nHost: factory.example\r\nCookie: __Host-door=\"@\"\r\nContent-Length: 2\r\n\r\n{}");
    check_gone(test, "POST /mcp HTTP/1.1\r\nHost: factory.example\r\nCookie: __Host-door\t=\t@\r\nContent-Length: 2\r\n\r\n{}");
    check_gone(test, "POST /mcp HTTP/1.1\r\nHost: factory.example\r\nCookie: a=b;\r\n $\r\nContent-Length: 2\r\n\r\n{}");
}

static void every_given_cookie_is_wiped(ctest_t *test) {
    check_gone(test, "POST /mcp HTTP/1.1\r\nHost: factory.example\r\nCookie: $; &\r\nContent-Length: 2\r\n\r\n{}");
    check_gone(test, "POST /mcp HTTP/1.1\r\nHost: factory.example\r\nCookie: $\r\nCookie: &\r\nContent-Length: 2\r\n\r\n{}");
    check_gone(test, "POST /mcp HTTP/1.1\r\nHost: factory.example\r\nCookie: __Host-door=; &\r\nContent-Length: 2\r\n\r\n{}");
}

static void an_unfinished_head_is_wiped_too(ctest_t *test) {
    check_gone(test, "POST /mcp HTTP/1.1\r\nHost: factory.example\r\nCookie: $");
    check_gone(test, "$");
    check_gone(test, "__Host-door=");
    check_gone(test, "__Host-door");
}

static void the_same_signs_elsewhere_are_wiped(ctest_t *test) {
    check_gone(test, "GET /@ HTTP/1.1\r\nCookie: __Host-door=x; $\r\nX-Copy: @\r\n\r\n@@");
    check_gone(test, "@ /mcp HTTP/1.1\r\nCookie: $\r\n\r\n@");
}

static void the_value_and_its_copy_become_zeros(ctest_t *test) {
    static const char start[] = "POST /mcp HTTP/1.1\r\nCookie: __Host-door=";
    static const char middle[] = "\r\n\r\n[";
    unsigned char wanted[sizeof start + sizeof middle + 2 * SESSIONCHECK_TOKEN_SIGNS] = {0};
    size_t copy_at = sizeof start - 1u + SESSIONCHECK_TOKEN_SIGNS + sizeof middle - 1u;
    memcpy(wanted, start, sizeof start - 1u);
    memcpy(wanted + sizeof start - 1u + SESSIONCHECK_TOKEN_SIGNS, middle, sizeof middle - 1u);
    wanted[copy_at + SESSIONCHECK_TOKEN_SIGNS] = ']';
    store_wiped("POST /mcp HTTP/1.1\r\nCookie: $\r\n\r\n[@]");
    CHECK_EQ_MEM(test, request_now.bytes, request_now.len, wanted, copy_at + SESSIONCHECK_TOKEN_SIGNS + 1u);
}

static void the_signs_are_those_of_the_cookie_with_the_whole_name(ctest_t *test) {
    check_gone(test, "POST /mcp HTTP/1.1\r\nCookie: x&; $\r\n\r\n@");
    check_gone(test, "POST /mcp HTTP/1.1\r\nCookie: a=x &; $\r\n\r\n@");
    check_gone(test, "POST /mcp HTTP/1.1\r\nX-Note: a;&\r\nCookie:$\r\n\r\n@");
    check_gone(test, "POST /mcp HTTP/1.1\r\nX-Cookie: &\r\nCOOKIE: a=b;\t$; c=d\r\n\r\n@");
    check_gone(test, "POST /mcp HTTP/1.1\r\nCustom-Note: a;&\r\nCookie: $\r\n\r\n@");
    check_gone(test, "POST /mcp HTTP/1.1\r\nRookie: a;&\r\nCookie: $\r\n\r\n@");
}

static void a_value_that_is_too_short_does_not_count(ctest_t *test) {
    check_gone(test, "POST /mcp HTTP/1.1\r\nCookie: __Host-door=aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\r\nCookie: $\r\n\r\n@");
    check_gone(test, "POST /mcp HTTP/1.1\r\nCookie: __Host-door=x; $\r\n\r\n@");
}

static void without_the_whole_name_the_first_long_value_counts(ctest_t *test) {
    check_gone(test, "POST /mcp HTTP/1.1\r\nCookie: x$\r\n\r\n@");
    check_gone(test, "POST /mcp HTTP/1.1\r\nX-Note: $\r\nCookie: a=b\r\n\r\n@");
    check_gone(test, "POST /mcp HTTP/1.1\r\nCookie: x__Host-door=short; x$\r\n\r\n@");
}

static void only_the_first_value_is_looked_for_elsewhere(ctest_t *test) {
    store_wiped("POST /mcp HTTP/1.1\r\nCookie: __Host-door=short; $; &\r\n\r\n[@,#]");
    CHECK(test, !holds(sessioncheck_kit_signs_anna));
    CHECK(test, holds("\r\n\r\n["));
    CHECK(test, holds(",4OHi4-Tl5ufo6err7O3u7_Dx8vP09fb3-Pn6-_z9_v8]"));
}

static void a_cookie_with_a_longer_name_opens_nothing_and_stops_nothing(ctest_t *test) {
    sessioncheck_kit_world *world = sessioncheck_kit_fresh();
    CHECK(test, sessioncheck_kit_reads(world, "x&; $"));
    CHECK(test, world->person.person == SESSIONCHECK_KIT_ANNA);
    CHECK(test, !sessioncheck_kit_reads(world, "x&"));
    CHECK(test, sessioncheck_kit_nobody(world));
}

static void the_rest_of_the_request_stays(ctest_t *test) {
    static const char body[] = "{\"text\":\"what is __Host-door=abc; for?\"}";
    store_wiped("GET /help/__Host-door HTTP/1.1\r\nCookie: a=b; $; c=d\r\nAccept: */*\r\n\r\n"
                "{\"text\":\"what is __Host-door=abc; for?\"}");
    CHECK(test, holds("GET /help/__Host-door HTTP/1.1\r\nCookie: a=b; __Host-door="));
    CHECK(test, holds("; c=d\r\nAccept: */*\r\n\r\n"));
    CHECK(test, holds(body));
    CHECK(test, !holds(sessioncheck_kit_signs_anna));
}

static void the_next_line_stays(ctest_t *test) {
    store_wiped("GET / HTTP/1.1\r\nCookie: $\r\nAccept: */*\r\n\r\n");
    CHECK(test, holds("\r\nAccept: */*\r\n\r\n"));
    CHECK(test, !holds(sessioncheck_kit_signs_anna));
    store_wiped("GET / HTTP/1.1\nCookie: $\nAccept: */*\n\n");
    CHECK(test, holds("\nAccept: */*\n\n"));
    CHECK(test, !holds(sessioncheck_kit_signs_anna));
}

static void a_request_without_the_cookie_stays(ctest_t *test) {
    static const char text[] = "POST /mcp HTTP/1.1\r\nHost: factory.example\r\nCookie: a=b\r\nContent-Length: 2\r\n\r\n{}";
    store_wiped(text);
    CHECK_EQ_MEM(test, request_now.bytes, request_now.len, text, sizeof text - 1u);
    store_wiped("");
    sessioncheck_wipe(NULL, 0);
    CHECK(test, request_now.bytes[0] == 'z');
}

CTEST_SUITE("sessioncheck_wipe",
    {"the_stored_request_has_no_cookie", the_stored_request_has_no_cookie},
    {"every_given_cookie_is_wiped", every_given_cookie_is_wiped},
    {"an_unfinished_head_is_wiped_too", an_unfinished_head_is_wiped_too},
    {"the_same_signs_elsewhere_are_wiped", the_same_signs_elsewhere_are_wiped},
    {"the_value_and_its_copy_become_zeros", the_value_and_its_copy_become_zeros},
    {"the_signs_are_those_of_the_cookie_with_the_whole_name", the_signs_are_those_of_the_cookie_with_the_whole_name},
    {"a_value_that_is_too_short_does_not_count", a_value_that_is_too_short_does_not_count},
    {"without_the_whole_name_the_first_long_value_counts", without_the_whole_name_the_first_long_value_counts},
    {"only_the_first_value_is_looked_for_elsewhere", only_the_first_value_is_looked_for_elsewhere},
    {"a_cookie_with_a_longer_name_opens_nothing_and_stops_nothing", a_cookie_with_a_longer_name_opens_nothing_and_stops_nothing},
    {"the_rest_of_the_request_stays", the_rest_of_the_request_stays},
    {"the_next_line_stays", the_next_line_stays},
    {"a_request_without_the_cookie_stays", a_request_without_the_cookie_stays})
