#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/keyserve/src/keyserve_internal.h"

typedef struct keyserve_named {
    const char *text;
    keyserve_route route;
    uint32_t number;
    uint32_t change;
} keyserve_named;

static keyserve_address keyserve_read_text(const char *text) {
    unsigned char bytes[96] = {0};
    size_t len = strlen(text);
    if (len > sizeof bytes) return (keyserve_address){.route = KEYSERVE_ROUTE_NONE, .number = 0, .change = 0, .run = {0}};
    memcpy(bytes, text, len);
    return keyserve_address_read((webhead_bytes){.bytes = bytes, .len = len});
}

static void keyserve_every_address_of_the_page_is_read(ctest_t *test) {
    static const keyserve_named named[] = {{"/keys", KEYSERVE_ROUTE_PAGE, 0, 0},
                                           {"/keys/app.js", KEYSERVE_ROUTE_SCRIPT, 0, 0},
                                           {"/keys/app.css", KEYSERVE_ROUTE_STYLE, 0, 0},
                                           {"/keys/list", KEYSERVE_ROUTE_LIST, 0, 0},
                                           {"/keys/screen", KEYSERVE_ROUTE_SCREEN, 0, 0},
                                           {"/keys/screen/again", KEYSERVE_ROUTE_SCREEN_AGAIN, 0, 0},
                                           {"/keys/shell.js", KEYSERVE_ROUTE_SHELL, 0, 0},
                                           {"/keys/0123456789abcdef0123456789abcdef/7/0", KEYSERVE_ROUTE_SET, 7, 0},
                                           {"/keys/0123456789abcdef0123456789abcdef/32/4294967295", KEYSERVE_ROUTE_SET, 32, 4294967295u},
                                           {"/keys/0123456789abcdef0123456789abcdef/1/12/back", KEYSERVE_ROUTE_BACK, 1, 12},
                                           {"/keys/0123456789abcdef0123456789abcdef/1/12/remove", KEYSERVE_ROUTE_REMOVE, 1, 12}};
    for (size_t index = 0; index < sizeof named / sizeof named[0]; index++) {
        keyserve_address address = keyserve_read_text(named[index].text);
        CHECK_EQ_U64(test, address.route, named[index].route);
        CHECK_EQ_U64(test, address.number, named[index].number);
        CHECK_EQ_U64(test, address.change, named[index].change);
    }
}

static void keyserve_check_no_address(ctest_t *test, const char *text) {
    static const char nothing[KEYSERVE_RUN_SIGNS] = {0};
    keyserve_address address = keyserve_read_text(text);
    CHECK_EQ_U64(test, address.route, KEYSERVE_ROUTE_NONE);
    CHECK_EQ_U64(test, address.number, 0);
    CHECK_EQ_U64(test, address.change, 0);
    CHECK(test, memcmp(address.run, nothing, sizeof nothing) == 0);
}

static void keyserve_every_other_address_is_no_address(ctest_t *test) {
    static const char *const fixed[] = {"", "/", "/key", "/keys/", "/keys?", "/keys/list/", "/keys/list?all", "/Keys", "/keys/app.JS",
                                        "/keys/screen/", "/keys/screen?again", "/keys/screen/again/", "/keys/screen/Again",
                                        "/keys/shell.js/", "/keys/shell"};
    static const char *const ends[] = {"", "/", "/7", "/7/", "//1", "//7/1", "/7//back", "/07/1", "/7/01", "/7/1/", "/+7/1", "/7/-1",
                                       "/7/1/Back", "/7/1/back/", "/7/1/back?now", "/7/1back", "/7/1%2fback", "/7/4294967296",
                                       "/7/18446744073709551617", "/4294967296/1", "/7/99999999999999999999999999999999", "/a/1", "/7/ 1"};
    for (size_t index = 0; index < sizeof fixed / sizeof fixed[0]; index++) keyserve_check_no_address(test, fixed[index]);
    for (size_t index = 0; index < sizeof ends / sizeof ends[0]; index++) {
        char text[96] = "/keys/0123456789abcdef0123456789abcdef";
        size_t start = strlen(text);
        memcpy(text + start, ends[index], strlen(ends[index]) + 1u);
        keyserve_check_no_address(test, text);
    }
}

static void keyserve_a_run_is_32_small_hex_signs(ctest_t *test) {
    static const char *const wrong[] = {"/keys/7/0", "/keys//7/0", "/keys/0123456789abcdef0123456789abcde/7/0",
                                        "/keys/0123456789abcdef0123456789abcdef0/7/0", "/keys/0123456789ABCDEF0123456789abcdef/7/0",
                                        "/keys/0123456789abcdeg0123456789abcdef/7/0", "/keys/0123456789abcde`0123456789abcdef/7/0",
                                        "/keys/ 123456789abcdef0123456789abcdef/7/0", "/keys/list/7/0"};
    keyserve_address address = keyserve_read_text("/keys/0123456789abcdef0123456789abcdef/7/0");
    CHECK(test, memcmp(address.run, "0123456789abcdef0123456789abcdef", sizeof address.run) == 0);
    for (size_t index = 0; index < sizeof wrong / sizeof wrong[0]; index++) keyserve_check_no_address(test, wrong[index]);
}

static void keyserve_each_route_has_one_method(ctest_t *test) {
    CHECK(test, strcmp(keyserve_method_of(KEYSERVE_ROUTE_PAGE), "GET") == 0);
    CHECK(test, strcmp(keyserve_method_of(KEYSERVE_ROUTE_LIST), "GET") == 0);
    CHECK(test, strcmp(keyserve_method_of(KEYSERVE_ROUTE_SET), "PUT") == 0);
    CHECK(test, strcmp(keyserve_method_of(KEYSERVE_ROUTE_BACK), "POST") == 0);
    CHECK(test, strcmp(keyserve_method_of(KEYSERVE_ROUTE_REMOVE), "POST") == 0);
    CHECK(test, !keyserve_changes_a_key(KEYSERVE_ROUTE_NONE) && !keyserve_changes_a_key(KEYSERVE_ROUTE_LIST));
}

CTEST_SUITE("keyserve_address", {"every_address_of_the_page_is_read", keyserve_every_address_of_the_page_is_read},
            {"every_other_address_is_no_address", keyserve_every_other_address_is_no_address},
            {"a_run_is_32_small_hex_signs", keyserve_a_run_is_32_small_hex_signs},
            {"each_route_has_one_method", keyserve_each_route_has_one_method})
