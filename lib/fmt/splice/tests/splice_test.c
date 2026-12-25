#include <stddef.h>

#include "ctest/ctest.h"
#include "lib/fmt/splice/tests/splice_kit.h"

typedef struct splice_wanted {
    splice_kind kind;
    size_t place;
    size_t removed;
    const char *bytes;
} splice_wanted;

static void splice_case(ctest_t *test, core_str_t before, core_str_t after, splice_wanted wanted) {
    splice_change change = {1, 1, {"x", 1}};
    core_str_t written;
    CHECK_EQ_I64(test, splice_of(before, after, &change), wanted.kind);
    CHECK_EQ_U64(test, change.place, wanted.place);
    CHECK_EQ_U64(test, change.removed, wanted.removed);
    CHECK(test, core_str_eq(change.bytes, splice_kit_text(wanted.bytes)));
    CHECK_EQ_I64(test, splice_kit_apply(before, &change, &written), SPLICE_APPLIED);
    CHECK(test, core_str_eq(written, after));
    CHECK(test, splice_kit_is_smallest(before, after, &change));
}

static void splice_words(ctest_t *test, const char *before, const char *after, splice_wanted wanted) {
    splice_case(test, splice_kit_text(before), splice_kit_text(after), wanted);
}

static void the_common_beginning_and_end_are_left_out(ctest_t *test) {
    splice_words(test, "one two three", "one 2 three", (splice_wanted){SPLICE_CHANGED, 4, 3, "2"});
}

static void beginning_and_end_do_not_overlap(ctest_t *test) {
    splice_words(test, "aaa", "aa", (splice_wanted){SPLICE_CHANGED, 2, 1, ""});
    splice_words(test, "aa", "aaa", (splice_wanted){SPLICE_CHANGED, 2, 0, "a"});
    splice_words(test, "abcabc", "abc", (splice_wanted){SPLICE_CHANGED, 3, 3, ""});
}

static void two_places_give_one_piece_over_both(ctest_t *test) {
    splice_words(test, "one\ntwo\nthree\nfour\n", "one\n2\nthree\n4\n",
                 (splice_wanted){SPLICE_CHANGED, 4, 14, "2\nthree\n4"});
}

static void an_empty_file_and_no_change(ctest_t *test) {
    static const core_str_t nothing = {NULL, 0};
    splice_change change = {1, 1, {"x", 1}};
    splice_words(test, "", "", (splice_wanted){SPLICE_SAME, 0, 0, ""});
    splice_case(test, nothing, nothing, (splice_wanted){SPLICE_SAME, 0, 0, ""});
    splice_words(test, "abc", "abc", (splice_wanted){SPLICE_SAME, 0, 0, ""});
    CHECK_EQ_I64(test, splice_of(splice_kit_text("abc"), splice_kit_text("abc"), &change), SPLICE_SAME);
    CHECK(test, change.bytes.ptr == NULL);
    splice_words(test, "", "abc", (splice_wanted){SPLICE_FILLED, 0, 0, "abc"});
    splice_case(test, nothing, splice_kit_text("abc"), (splice_wanted){SPLICE_FILLED, 0, 0, "abc"});
    splice_words(test, "abc", "", (splice_wanted){SPLICE_EMPTIED, 0, 3, ""});
    splice_case(test, splice_kit_text("abc"), nothing, (splice_wanted){SPLICE_EMPTIED, 0, 3, ""});
}

static void a_cyrillic_letter_is_not_cut(ctest_t *test) {
    splice_words(test, "\xD0\xB4", "\xD0\xB5", (splice_wanted){SPLICE_CHANGED, 0, 2, "\xD0\xB5"});
    splice_words(test, "\xD0\xB0\xD0\xB4!", "\xD0\xB0\xD0\xB5!", (splice_wanted){SPLICE_CHANGED, 2, 2, "\xD0\xB5"});
    splice_words(test, "\xD1\x80", "\xD0\x80", (splice_wanted){SPLICE_CHANGED, 0, 2, "\xD0\x80"});
    splice_words(test, "\xD0\xB4\xD0\xB6", "\xD0\xB6", (splice_wanted){SPLICE_CHANGED, 0, 2, ""});
    splice_words(test, "\xD0\xB4", "\xD0\xB5\xD0\xB4", (splice_wanted){SPLICE_CHANGED, 0, 0, "\xD0\xB5"});
    splice_words(test, "\xD0\xB4", "\xD0\xB4\xD0\xB4\xD0\xB4",
                 (splice_wanted){SPLICE_CHANGED, 2, 0, "\xD0\xB4\xD0\xB4"});
}

static void longer_characters_are_not_cut(ctest_t *test) {
    splice_words(test, "\xE2\x82\xAC", "\xE2\x88\x82", (splice_wanted){SPLICE_CHANGED, 0, 3, "\xE2\x88\x82"});
    splice_words(test, "\xF0\x9F\x98\x80", "\xF0\x9F\x98\x81",
                 (splice_wanted){SPLICE_CHANGED, 0, 4, "\xF0\x9F\x98\x81"});
}

static void bytes_that_are_no_text_are_cut_anywhere(ctest_t *test) {
    static const char zero[] = {'a', '\0', '\0', 'b'};
    static const core_str_t two_zeros = {zero, sizeof zero};
    static const char single[] = {'a', '\0', 'b'};
    static const core_str_t one_zero = {single, sizeof single};
    splice_change change;
    core_str_t written;
    splice_words(test, "\xD0\xB4\xFF", "\xD0\xB5\xFF", (splice_wanted){SPLICE_CHANGED, 1, 1, "\xB5"});
    splice_words(test, "\xD0\xB4", "\xD0\xB5\xFF", (splice_wanted){SPLICE_CHANGED, 1, 1, "\xB5\xFF"});
    splice_words(test, "\xD0\xB5\xFF", "\xD0\xB4", (splice_wanted){SPLICE_CHANGED, 1, 2, "\xB4"});
    splice_words(test, "\xB4", "\xB5", (splice_wanted){SPLICE_CHANGED, 0, 1, "\xB5"});
    splice_case(test, two_zeros, one_zero, (splice_wanted){SPLICE_CHANGED, 2, 1, ""});
    CHECK_EQ_I64(test, splice_of(one_zero, two_zeros, &change), SPLICE_CHANGED);
    CHECK_EQ_U64(test, change.place, 2);
    CHECK_EQ_U64(test, change.removed, 0);
    CHECK_EQ_MEM(test, change.bytes.ptr, change.bytes.len, zero + 1, 1);
    CHECK_EQ_I64(test, splice_kit_apply(one_zero, &change, &written), SPLICE_APPLIED);
    CHECK_EQ_MEM(test, written.ptr, written.len, zero, sizeof zero);
}

CTEST_SUITE("splice", {"the_common_beginning_and_end_are_left_out", the_common_beginning_and_end_are_left_out},
            {"beginning_and_end_do_not_overlap", beginning_and_end_do_not_overlap},
            {"two_places_give_one_piece_over_both", two_places_give_one_piece_over_both},
            {"an_empty_file_and_no_change", an_empty_file_and_no_change},
            {"a_cyrillic_letter_is_not_cut", a_cyrillic_letter_is_not_cut},
            {"longer_characters_are_not_cut", longer_characters_are_not_cut},
            {"bytes_that_are_no_text_are_cut_anywhere", bytes_that_are_no_text_are_cut_anywhere})
