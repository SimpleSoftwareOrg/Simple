#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/fmt/gitrows/tests/gitrows_kit.h"

static char g_text[GITROWS_KIT_TEXT];

static bool cut_anywhere_is_same(gitrows_kit_reader *reader, core_str_t text) {
    for (size_t cut = 0; cut <= text.len; cut++) {
        if (!gitrows_kit_same(reader, text, cut, GITROWS_KIT_PIECE)) return false;
    }
    return true;
}

static void t_a_listing_cut_at_every_byte_reads_the_same(ctest_t *test) {
    CHECK(test, cut_anywhere_is_same(gitrows_kit_read_listing, gitrows_kit_short_listing()));
    CHECK(test, cut_anywhere_is_same(gitrows_kit_read_listing, gitrows_kit_long_listing()));
}

static void t_contents_cut_at_every_byte_read_the_same(ctest_t *test) {
    CHECK(test, cut_anywhere_is_same(gitrows_kit_read_contents, gitrows_kit_short_contents()));
    CHECK(test, cut_anywhere_is_same(gitrows_kit_read_contents, gitrows_kit_long_contents()));
}

static void t_one_byte_at_a_time_reads_the_same(ctest_t *test) {
    CHECK(test, gitrows_kit_same(gitrows_kit_read_listing, gitrows_kit_short_listing(), 1, 1));
    CHECK(test, gitrows_kit_same(gitrows_kit_read_listing, gitrows_kit_long_listing(), 1, 1));
    CHECK(test, gitrows_kit_same(gitrows_kit_read_contents, gitrows_kit_short_contents(), 1, 1));
    CHECK(test, gitrows_kit_same(gitrows_kit_read_contents, gitrows_kit_long_contents(), 1, 1));
}

static bool over_after(gitrows_kit_reader *reader, core_str_t text, size_t length) {
    core_buf_t into;
    gitrows_kit_require(core_buf_init(&into, g_text, sizeof g_text));
    return reader((core_str_t){text.ptr, length}, GITROWS_KIT_PIECE, GITROWS_KIT_PIECE, &into);
}

static void t_only_whole_rows_are_over(ctest_t *test) {
    static const size_t ends[] = {0, 68, 135, 214, 288, 354, 423, 491};
    core_str_t text = gitrows_kit_short_listing();
    size_t next = 0;
    CHECK_EQ_U64(test, text.len, ends[sizeof ends / sizeof ends[0] - 1u]);
    for (size_t length = 0; length <= text.len; length++) {
        bool is_end = length == ends[next];
        CHECK_EQ_U64(test, over_after(gitrows_kit_read_listing, text, length), is_end);
        if (is_end) next++;
    }
}

static void t_only_whole_objects_are_over(ctest_t *test) {
    static const size_t ends[] = {0, 74, 123, 172, 235, 295};
    core_str_t text = gitrows_kit_short_contents();
    size_t next = 0;
    CHECK_EQ_U64(test, text.len, ends[sizeof ends / sizeof ends[0] - 1u]);
    for (size_t length = 0; length <= text.len; length++) {
        bool is_end = length == ends[next];
        CHECK_EQ_U64(test, over_after(gitrows_kit_read_contents, text, length), is_end);
        if (is_end) next++;
    }
}

CTEST_SUITE("gitrows_cut",
            {"a_listing_cut_at_every_byte_reads_the_same", t_a_listing_cut_at_every_byte_reads_the_same},
            {"contents_cut_at_every_byte_read_the_same", t_contents_cut_at_every_byte_read_the_same},
            {"one_byte_at_a_time_reads_the_same", t_one_byte_at_a_time_reads_the_same},
            {"only_whole_rows_are_over", t_only_whole_rows_are_over},
            {"only_whole_objects_are_over", t_only_whole_objects_are_over})
