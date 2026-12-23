#include <stddef.h>

#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_utf8/posting_utf8.h"

static void t_prefix_stops_on_invalid_sequence_and_limit(ctest_t *test) {
    CHECK_EQ_U64(test, posting_utf8_prefix("abc", 3, 3), 3);
    CHECK_EQ_U64(test, posting_utf8_prefix("a\xC3\xA9z", 4, 4), 4);
    CHECK_EQ_U64(test, posting_utf8_prefix("a\xC3\xA9z", 4, 2), 1);
    CHECK_EQ_U64(test, posting_utf8_prefix("a\xC3", 2, 2), 1);
    CHECK_EQ_U64(test, posting_utf8_prefix("a\x80z", 3, 3), 1);
    CHECK_EQ_U64(test, posting_utf8_prefix("a\xE0\x80\x80z", 5, 5), 1);
    CHECK_EQ_U64(test, posting_utf8_prefix("a\xF4\x90\x80\x80z", 6, 6), 1);
    CHECK_EQ_U64(test, posting_utf8_prefix("a\0z", 3, 3), 1);
    CHECK_EQ_U64(test, posting_utf8_prefix(NULL, 3, 3), 0);
    CHECK_EQ_U64(test, posting_utf8_prefix("abc", 3, 0), 0);
}

static bool utf8_test_says(const char *text) {
    return posting_utf8_says_something(text, strlen(text));
}

static void t_only_a_text_with_something_to_see_says_something(ctest_t *test) {
    static const char *const silent[] = {"", " ", "\t\r\n", "\x7F", "\xC2\x85", "\xC2\xA0", "\xC2\xAD", "\xE2\x80\x80",
                                         "\xE2\x80\x8B\xE2\x80\x8F", "\xE2\x80\xA8", "\xE2\x81\xA0", "\xE2\x81\xAF",
                                         "\xE2\xA0\x80", "\xE3\x80\x80", "\xE3\x85\xA4", "\xEF\xB8\x8F", "\xEF\xBB\xBF",
                                         "\xF3\xA0\x80\xA0 \xE2\x80\x8D"};
    static const char *const spoken[] = {"a", "-", " . ", "\xD0\xB6", "\xE2\x9D\xA4\xEF\xB8\x8F", "\xF0\x9F\x8E\x89",
                                         "\xE2\x80\x90", "\xFF", "\xE2\x80"};
    for (size_t index = 0; index < sizeof silent / sizeof silent[0]; index++) CHECK(test, !utf8_test_says(silent[index]));
    for (size_t index = 0; index < sizeof spoken / sizeof spoken[0]; index++) CHECK(test, utf8_test_says(spoken[index]));
    CHECK(test, !posting_utf8_says_something("\0 \0", 3));
    CHECK(test, !posting_utf8_says_something("a", 0));
    CHECK(test, !posting_utf8_says_something(NULL, 3));
}

CTEST_SUITE("posting_utf8",
            {"prefix_stops_on_invalid_sequence_and_limit", t_prefix_stops_on_invalid_sequence_and_limit},
            {"only_a_text_with_something_to_see_says_something", t_only_a_text_with_something_to_see_says_something})
