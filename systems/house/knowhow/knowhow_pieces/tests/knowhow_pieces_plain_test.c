#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/house/knowhow/knowhow_pieces/knowhow_pieces.h"

static char knowhow_pieces_plain_big[802];
static char knowhow_pieces_plain_out[810];

static void knowhow_pieces_plain_check(ctest_t *test, const char *source, const char *expected) {
    core_str_t view = {source, strlen(source)};
    size_t written = knowhow_pieces_plain(view, knowhow_pieces_plain_out, sizeof knowhow_pieces_plain_out);
    CHECK_EQ_MEM(test, knowhow_pieces_plain_out, written, expected, strlen(expected));
}

static void knowhow_pieces_test_plain_source_limit(ctest_t *test) {
    memset(knowhow_pieces_plain_big, 'a', 801);
    memset(knowhow_pieces_plain_out, 0x5A, sizeof knowhow_pieces_plain_out);
    size_t ok_len = knowhow_pieces_plain((core_str_t){knowhow_pieces_plain_big, 800}, knowhow_pieces_plain_out, 800);
    CHECK_EQ_U64(test, ok_len, 800);
    knowhow_pieces_plain_out[0] = 0x5A;
    size_t over_len = knowhow_pieces_plain((core_str_t){knowhow_pieces_plain_big, 801}, knowhow_pieces_plain_out, 801);
    CHECK_EQ_U64(test, over_len, 0);
    CHECK_EQ_U64(test, (unsigned char)knowhow_pieces_plain_out[0], 0x5A);
}

static void knowhow_pieces_test_plain_pairs_and_nesting(ctest_t *test) {
    knowhow_pieces_plain_check(test, "a ** b", "a ** b");
    knowhow_pieces_plain_check(test, "**a** and **b", "a and **b");
    knowhow_pieces_plain_check(test, "**a __b__**", "a b");
    knowhow_pieces_plain_check(test, "****", "****");
    knowhow_pieces_plain_check(test, "__", "__");
    knowhow_pieces_plain_check(test, "``", "``");
    knowhow_pieces_plain_check(test, "**a** __b__ `c`", "a b c");
}

static void knowhow_pieces_test_plain_backticks_keep_inner(ctest_t *test) {
    knowhow_pieces_plain_check(test, "`a**b**`", "a**b**");
    knowhow_pieces_plain_check(test, "`[a](b)`", "[a](b)");
    knowhow_pieces_plain_check(test, "**a `b**c` d**", "a b**c d");
    knowhow_pieces_plain_check(test, "**`a**b`", "**a**b");
    knowhow_pieces_plain_check(test, "**`a**b`c**", "a**bc");
    knowhow_pieces_plain_check(test, "`a**b**", "`ab");
}

static void knowhow_pieces_test_plain_links(ctest_t *test) {
    knowhow_pieces_plain_check(test, "[a](b__c__d)", "a (b__c__d)");
    knowhow_pieces_plain_check(test, "[**a** __b__](addr)", "a b (addr)");
    knowhow_pieces_plain_check(test, "**[a](b**c)**", "a (b**c)");
    knowhow_pieces_plain_check(test, "[a[b](c)", "[ab (c)");
    knowhow_pieces_plain_check(test, "[](a)", "[](a)");
    knowhow_pieces_plain_check(test, "[a] (b)", "[a] (b)");
    knowhow_pieces_plain_check(test, "[a]()", "[a]()");
    knowhow_pieces_plain_check(test, "[a](b c)", "[a](b c)");
    knowhow_pieces_plain_check(test, "[a](b(c)d)", "[a](b(c)d)");
    knowhow_pieces_plain_check(test, "[a\nb](c)", "[a\nb](c)");
}

static void knowhow_pieces_test_plain_crlf_and_raw_bytes(ctest_t *test) {
    const unsigned char raw[6] = {'a', '\r', '\n', 0x00, 0x01, 0xFF};
    const unsigned char expect[5] = {'a', '\n', 0x00, 0x01, 0xFF};
    core_str_t view = {(const char *)raw, sizeof raw};
    size_t written = knowhow_pieces_plain(view, knowhow_pieces_plain_out, sizeof knowhow_pieces_plain_out);
    CHECK_EQ_MEM(test, knowhow_pieces_plain_out, written, expect, sizeof expect);
    knowhow_pieces_plain_check(test, "a\rb", "a\rb");
}

static void knowhow_pieces_test_plain_room_and_guard_utf8(ctest_t *test) {
    const char source[10] = {'a', (char)0xF0, (char)0x9F, (char)0x98, (char)0x80, 'b', (char)0xF0, (char)0x9F, (char)0x98, (char)0x80};
    const size_t expected[11] = {0, 1, 1, 1, 1, 5, 6, 6, 6, 6, 10};
    core_str_t view = {source, sizeof source};
    for (size_t room = 0; room <= sizeof source; room++) {
        memset(knowhow_pieces_plain_out, 0x5A, sizeof knowhow_pieces_plain_out);
        size_t written = knowhow_pieces_plain(view, knowhow_pieces_plain_out, room);
        CHECK_EQ_U64(test, written, expected[room]);
        CHECK_EQ_U64(test, (unsigned char)knowhow_pieces_plain_out[room], 0x5A);
        CHECK_EQ_MEM(test, knowhow_pieces_plain_out, written, source, expected[room]);
    }
    CHECK_EQ_U64(test, knowhow_pieces_plain(view, NULL, 0), 0);
}

static void knowhow_pieces_test_plain_invalid_cont_room(ctest_t *test) {
    const unsigned char raw[5] = {0x80, 0x80, 0x80, 0x80, 0x80};
    core_str_t view = {(const char *)raw, sizeof raw};
    size_t written = knowhow_pieces_plain(view, knowhow_pieces_plain_out, 4);
    CHECK_EQ_U64(test, written, 4);
}

CTEST_SUITE(
    "knowhow_pieces_plain",
    {"plain_source_limit", knowhow_pieces_test_plain_source_limit},
    {"plain_pairs_and_nesting", knowhow_pieces_test_plain_pairs_and_nesting},
    {"plain_backticks_keep_inner", knowhow_pieces_test_plain_backticks_keep_inner},
    {"plain_links", knowhow_pieces_test_plain_links},
    {"plain_crlf_and_raw_bytes", knowhow_pieces_test_plain_crlf_and_raw_bytes},
    {"plain_room_and_guard_utf8", knowhow_pieces_test_plain_room_and_guard_utf8},
    {"plain_invalid_cont_room", knowhow_pieces_test_plain_invalid_cont_room})
