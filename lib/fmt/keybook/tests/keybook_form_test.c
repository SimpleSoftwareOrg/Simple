#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/keybook/tests/keybook_bench.h"

static char text[1100];

static bool fits(uint32_t form, const char *value) {
    keybook_rule rule = {1, 0, form, 0, "DEMO_TOKEN", {NULL}, "", "", ""};
    return keybook_form_ok(&rule, core_str_from_cstr(value));
}

static const char *run_of(char byte, size_t len) {
    memset(text, byte, len);
    text[len] = '\0';
    return text;
}

static const char *bot_of(size_t digits, size_t tail) {
    memset(text, '1', digits);
    text[digits] = ':';
    memset(text + digits + 1u, 'a', tail);
    text[digits + 1u + tail] = '\0';
    return text;
}

static void t_a_bot_token_has_6_to_12_digits_and_30_to_64_more(ctest_t *test) {
    CHECK(test, fits(1, bot_of(6, 30)));
    CHECK(test, fits(1, bot_of(12, 64)));
    CHECK(test, !fits(1, bot_of(5, 30)));
    CHECK(test, !fits(1, bot_of(13, 30)));
    CHECK(test, !fits(1, bot_of(6, 29)));
    CHECK(test, !fits(1, bot_of(6, 65)));
}

static void t_a_bot_token_has_one_colon_and_word_bytes(ctest_t *test) {
    CHECK(test, fits(1, "123456:AZaz09_-AZaz09_-AZaz09_-AZaz09_-"));
    CHECK(test, !fits(1, "123456:AZaz09_-AZaz09_-AZaz09_-AZaz09_."));
    CHECK(test, !fits(1, "12345a:aaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"));
    CHECK(test, !fits(1, run_of('1', 40)));
}

static void t_a_number_is_1_to_32_digits(ctest_t *test) {
    CHECK(test, fits(2, "0"));
    CHECK(test, fits(2, run_of('9', 32)));
    CHECK(test, !fits(2, run_of('9', 33)));
    CHECK(test, !fits(2, ""));
    CHECK(test, !fits(2, "12a"));
}

static void t_a_long_key_is_16_to_1024_bytes(ctest_t *test) {
    CHECK(test, !fits(3, run_of('k', 15)));
    CHECK(test, fits(3, run_of('k', 16)));
    CHECK(test, fits(3, run_of('k', 1024)));
    CHECK(test, !fits(3, run_of('k', 1025)));
}

static void t_a_short_secret_is_12_to_256_bytes(ctest_t *test) {
    CHECK(test, !fits(4, run_of('s', 11)));
    CHECK(test, fits(4, run_of('s', 12)));
    CHECK(test, fits(4, run_of('s', 256)));
    CHECK(test, !fits(4, run_of('s', 257)));
}

static void t_every_form_takes_only_visible_ascii(ctest_t *test) {
    CHECK(test, fits(3, "!~!~!~!~!~!~!~!~"));
    CHECK(test, !fits(3, "kkkkkkkk kkkkkkkk"));
    CHECK(test, !fits(3, "kkkkkkkkkkkkkkkk\n"));
    CHECK(test, !fits(3, "kkkkkkkkkkkkkkkk\x7f"));
    CHECK(test, !fits(3, "kkkkkkkkkkkkkkkk\xc3\xa9"));
    CHECK(test, !fits(0, "kkkkkkkkkkkkkkkk"));
    CHECK(test, !fits(5, "kkkkkkkkkkkkkkkk"));
    CHECK(test, !keybook_form_ok(NULL, core_str_from_cstr("1")));
    keybook_rule rule = {1, 0, 2, 0, "DEMO_TOKEN", {NULL}, "", "", ""};
    CHECK(test, !keybook_form_ok(&rule, (core_str_t){NULL, 1}));
}

CTEST_SUITE("keybook_form",
    {"a_bot_token_has_6_to_12_digits_and_30_to_64_more", t_a_bot_token_has_6_to_12_digits_and_30_to_64_more},
    {"a_bot_token_has_one_colon_and_word_bytes", t_a_bot_token_has_one_colon_and_word_bytes},
    {"a_number_is_1_to_32_digits", t_a_number_is_1_to_32_digits},
    {"a_long_key_is_16_to_1024_bytes", t_a_long_key_is_16_to_1024_bytes},
    {"a_short_secret_is_12_to_256_bytes", t_a_short_secret_is_12_to_256_bytes},
    {"every_form_takes_only_visible_ascii", t_every_form_takes_only_visible_ascii})
