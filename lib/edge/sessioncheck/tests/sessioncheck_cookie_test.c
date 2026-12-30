#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/edge/sessioncheck/tests/sessioncheck_kit.h"

enum { NAME_END = sizeof "__Host-door=" - 1 };

typedef struct lines {
    const char *const *text;
    size_t count;
} lines;

static void check_lines(ctest_t *test, lines all, bool opens) {
    sessioncheck_kit_world *world = sessioncheck_kit_fresh();
    for (size_t index = 0; index < all.count; index++) {
        CHECK_EQ_I64(test, sessioncheck_kit_reads(world, all.text[index]), opens);
        CHECK_EQ_I64(test, sessioncheck_kit_nobody(world), !opens);
    }
}

static void the_cookie_twice_opens_nothing(ctest_t *test) {
    static const char *const text[] = {
        "$; $", "$; &", "$;$", "$;\t$", "$; a=b; __Host-door=", "__Host-door=; $", "__Host-door; $", "__Host-door =a; $"};
    check_lines(test, (lines){text, sizeof text / sizeof text[0]}, false);
}

static void two_cookie_lines_open_nothing(ctest_t *test) {
    sessioncheck_kit_world *world = sessioncheck_kit_fresh();
    CHECK(test, sessioncheck_kit_reads(world, "$"));
    world->request.cookie.count = 2;
    CHECK(test, !sessioncheck_run(&world->setup, &world->request, &world->person));
    world->request.cookie.count = 0;
    CHECK(test, !sessioncheck_run(&world->setup, &world->request, &world->person));
    CHECK(test, sessioncheck_kit_nobody(world));
}

static void no_cookie_opens_nothing(ctest_t *test) {
    static const char *const text[] = {NULL, "", ";", "a=b", "__Host-door", "__Host-door="};
    sessioncheck_kit_world *world = sessioncheck_kit_fresh();
    check_lines(test, (lines){text, sizeof text / sizeof text[0]}, false);
    world->request.cookie = (sessioncheck_field){.value = {NULL, 0}, .count = 1};
    CHECK(test, !sessioncheck_run(&world->setup, &world->request, &world->person));
}

static void other_cookies_beside_it_do_not_matter(ctest_t *test) {
    static const char *const text[] = {
        "$", "$;", "a=b; $", "a=b;$;c=d", "a=b;\t $; c=d", "__Host-door2=x; $; __host-door=y", "x__Host-door=x; $",
        "a=__Host-door=x; $", "$; __Host-door2=x", "$; __Host-doors"};
    check_lines(test, (lines){text, sizeof text / sizeof text[0]}, true);
}

static void another_name_opens_nothing(ctest_t *test) {
    static const char *const text[] = {
        "__Host-doo=@", "__Host-doors=@", "__host-door=@", "__Host-door:@", "door=@", "a $", "a=b, $", "__Host-door @"};
    check_lines(test, (lines){text, sizeof text / sizeof text[0]}, false);
}

static void another_length_opens_nothing(ctest_t *test) {
    static const char *const text[] = {"$A", "$=", "$ ", "__Host-door= @", "__Host-door=\"@\"", "$@"};
    check_lines(test, (lines){text, sizeof text / sizeof text[0]}, false);
}

static void a_shorter_token_opens_nothing(ctest_t *test) {
    static const uint8_t digest_short[PASSKEYS_DIGEST_BYTES] = {
        0xcb, 0xaa, 0x59, 0x02, 0x79, 0xe0, 0x49, 0x78, 0x9d, 0x77, 0x8e, 0xda, 0xc0, 0x5b, 0xe7, 0xdc,
        0xb3, 0x40, 0x87, 0x79, 0xa2, 0xf8, 0x2d, 0x80, 0xb8, 0x6d, 0x92, 0xc3, 0x13, 0xe6, 0xa5, 0x33};
    sessioncheck_kit_world *world = sessioncheck_kit_fresh();
    memcpy(world->sessions.rows[0].token_digest, digest_short, sizeof digest_short);
    CHECK(test, !sessioncheck_kit_reads(world, "__Host-door=AAECAwQFBgcICQoLDA0ODxAREhMUFRYXGBkaGxwdHg"));
    CHECK(test, sessioncheck_kit_reads(world, "__Host-door=AAECAwQFBgcICQoLDA0ODxAREhMUFRYXGBkaGxwdHgA"));
}

static void another_sign_opens_nothing(ctest_t *test) {
    static const char bad[] = "+/=.,\" \t%\x7f\x80\xff";
    char line[SESSIONCHECK_KIT_ROOM];
    size_t len = sessioncheck_kit_fill("$", line);
    sessioncheck_kit_world *world = sessioncheck_kit_fresh();
    for (size_t place = NAME_END; place < len; place++) {
        char kept = line[place];
        for (size_t index = 0; index + 1u < sizeof bad; index++) {
            line[place] = bad[index];
            CHECK(test, !sessioncheck_kit_reads(world, line));
        }
        line[place] = kept;
    }
    CHECK(test, sessioncheck_kit_reads(world, line));
}

static void only_one_spelling_opens(ctest_t *test) {
    static const char spare[] = "9-_";
    char line[SESSIONCHECK_KIT_ROOM];
    size_t len = sessioncheck_kit_fill("$", line);
    sessioncheck_kit_world *world = sessioncheck_kit_fresh();
    for (size_t index = 0; index + 1u < sizeof spare; index++) {
        line[len - 1u] = spare[index];
        CHECK(test, !sessioncheck_kit_reads(world, line));
    }
}

static void a_missing_token_is_not_a_token_of_zeros(ctest_t *test) {
    static const char *const text[] = {NULL, "", "a=b", "__Host-door", "__Host-door=", "$; $", "$; &", "$A"};
    static const uint8_t digest_zeros[PASSKEYS_DIGEST_BYTES] = {
        0x66, 0x68, 0x7a, 0xad, 0xf8, 0x62, 0xbd, 0x77, 0x6c, 0x8f, 0xc1, 0x8b, 0x8e, 0x9f, 0x8e, 0x20,
        0x08, 0x97, 0x14, 0x85, 0x6e, 0xe2, 0x33, 0xb3, 0x90, 0x2a, 0x59, 0x1d, 0x0d, 0x5f, 0x29, 0x25};
    sessioncheck_kit_world *world = sessioncheck_kit_fresh();
    memcpy(world->sessions.rows[0].token_digest, digest_zeros, sizeof digest_zeros);
    CHECK(test, sessioncheck_kit_reads(world, "__Host-door=AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA"));
    for (size_t index = 0; index < sizeof text / sizeof text[0]; index++) {
        CHECK(test, !sessioncheck_kit_reads(world, text[index]));
        CHECK(test, sessioncheck_kit_nobody(world));
    }
}

CTEST_SUITE("sessioncheck_cookie",
    {"the_cookie_twice_opens_nothing", the_cookie_twice_opens_nothing},
    {"two_cookie_lines_open_nothing", two_cookie_lines_open_nothing},
    {"no_cookie_opens_nothing", no_cookie_opens_nothing},
    {"other_cookies_beside_it_do_not_matter", other_cookies_beside_it_do_not_matter},
    {"another_name_opens_nothing", another_name_opens_nothing},
    {"another_length_opens_nothing", another_length_opens_nothing},
    {"a_shorter_token_opens_nothing", a_shorter_token_opens_nothing},
    {"another_sign_opens_nothing", another_sign_opens_nothing},
    {"only_one_spelling_opens", only_one_spelling_opens},
    {"a_missing_token_is_not_a_token_of_zeros", a_missing_token_is_not_a_token_of_zeros})
