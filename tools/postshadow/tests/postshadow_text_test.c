#include <string.h>

#include "ctest/ctest.h"
#include "tools/postshadow/postshadow.h"

static postshadow_text_scratch txt_scratch;

static bool postshadow_txt_run(const char *left, const char *right, const postshadow_text_opts *opts,
                               postshadow_text_diff *diff) {
    postshadow_text_pair pair = {core_str_from_cstr(left), core_str_from_cstr(right)};
    return postshadow_compare_texts(pair, opts, &txt_scratch, diff);
}

static void postshadow_txt_trailing_space_toggle(ctest_t *test) {
    postshadow_text_opts on_opts = {true, true, true};
    postshadow_text_opts off_opts = {false, true, true};
    postshadow_text_diff diff;
    CHECK(test, postshadow_txt_run("alpha   \nbeta\t\n", "alpha\nbeta\n", &on_opts, &diff));
    CHECK(test, diff.equal);
    CHECK(test, postshadow_txt_run("alpha   \nbeta\n", "alpha\nbeta\n", &off_opts, &diff));
    CHECK(test, !diff.equal);
    CHECK_EQ_U64(test, diff.offset, 5);
}

static void postshadow_txt_trailing_empty_toggle(ctest_t *test) {
    postshadow_text_opts on_opts = {true, true, true};
    postshadow_text_opts off_opts = {true, false, true};
    postshadow_text_diff diff;
    CHECK(test, postshadow_txt_run("alpha\n\n\n", "alpha", &on_opts, &diff));
    CHECK(test, diff.equal);
    CHECK(test, postshadow_txt_run("alpha\n   \n", "alpha", &on_opts, &diff));
    CHECK(test, diff.equal);
    CHECK(test, postshadow_txt_run("alpha\n", "alpha\n\n", &off_opts, &diff));
    CHECK(test, !diff.equal);
    CHECK_EQ_U64(test, diff.offset, 6);
}

static void postshadow_txt_crlf_toggle(ctest_t *test) {
    postshadow_text_opts on_opts = {true, false, true};
    postshadow_text_opts off_opts = {true, false, false};
    postshadow_text_diff diff;
    CHECK(test, postshadow_txt_run("alpha\r\nbeta\r\n", "alpha\nbeta\n", &on_opts, &diff));
    CHECK(test, diff.equal);
    CHECK(test, postshadow_txt_run("alpha\r\nbeta\n", "alpha\nbeta\n", &off_opts, &diff));
    CHECK(test, !diff.equal);
    CHECK_EQ_U64(test, diff.offset, 5);
}

static void postshadow_txt_no_case_folding_or_unicode_norm(ctest_t *test) {
    postshadow_text_opts all_on = {true, true, true};
    postshadow_text_diff diff;
    CHECK(test, postshadow_txt_run("Hello", "hello", &all_on, &diff));
    CHECK(test, !diff.equal);
    CHECK_EQ_U64(test, diff.offset, 0);
    CHECK(test, postshadow_txt_run("cafe\xcc\x81", "caf\xc3\xa9", &all_on, &diff));
    CHECK(test, !diff.equal);
    CHECK_EQ_U64(test, diff.offset, 3);
    CHECK(test, postshadow_txt_run("alpha\xc2\xa0", "alpha", &all_on, &diff));
    CHECK(test, !diff.equal);
    CHECK_EQ_U64(test, diff.offset, 5);
}

static void postshadow_txt_first_differing_line_bounds(ctest_t *test) {
    postshadow_text_opts all_on = {true, true, true};
    const char *left = "first line\nsecond old\nthird\n";
    const char *right = "first line\nsecond new\nthird\n";
    postshadow_text_diff diff;
    CHECK(test, postshadow_txt_run(left, right, &all_on, &diff));
    CHECK(test, !diff.equal);
    CHECK_EQ_U64(test, diff.offset, 18);
    CHECK_EQ_MEM(test, left + diff.left_line_start, diff.left_line_len, "second old", 10);
    CHECK_EQ_MEM(test, right + diff.right_line_start, diff.right_line_len, "second new", 10);
}

CTEST_SUITE("postshadow_text",
            {"trailing_space_toggle", postshadow_txt_trailing_space_toggle},
            {"trailing_empty_toggle", postshadow_txt_trailing_empty_toggle},
            {"crlf_toggle", postshadow_txt_crlf_toggle},
            {"no_case_folding_or_unicode_norm", postshadow_txt_no_case_folding_or_unicode_norm},
            {"first_differing_line_bounds", postshadow_txt_first_differing_line_bounds})
