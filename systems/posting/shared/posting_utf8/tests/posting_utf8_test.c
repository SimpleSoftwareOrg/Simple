#include <stddef.h>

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

CTEST_SUITE("posting_utf8",
            {"prefix_stops_on_invalid_sequence_and_limit", t_prefix_stops_on_invalid_sequence_and_limit})
