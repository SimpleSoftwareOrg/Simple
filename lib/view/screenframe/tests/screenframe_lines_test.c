#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/screenframe/tests/screenframe_kit.h"

enum { LINES_BYTES = SCREENFRAME_TEXT_MAX + 1 };

static screenframe_part lines_part;

static bool lines_of(const char *words, uint32_t line) {
    return screenframe_kit_part(core_str_from_cstr(words), line, 1, &lines_part);
}

static const char *lines_first(const char *words, uint32_t line) {
    return lines_of(words, line) ? screenframe_kit_piece(&lines_part, 0) : "refused";
}

static core_str_t lines_repeat(const char *words, size_t count) {
    static char bytes[LINES_BYTES * 2];
    size_t each = strlen(words);
    for (size_t index = 0; index < count; index++) memcpy(bytes + index * each, words, each);
    return (core_str_t){.ptr = bytes, .len = count * each};
}

static uint32_t lines_in(core_str_t piece) {
    uint32_t count = 1;
    for (size_t index = 0; index < piece.len; index++) count += piece.ptr[index] == '\n' ? 1u : 0u;
    return count;
}

static void t_a_short_text_stays_as_it_is(ctest_t *test) {
    CHECK_EQ_STR(test, lines_first("Doors at ten.", 40), "Doors at ten.");
    CHECK_EQ_U64(test, lines_part.piece_count, 1);
    CHECK_EQ_U64(test, lines_part.parts, 1);
}

static void t_lines_break_after_a_space(ctest_t *test) {
    CHECK_EQ_STR(test, lines_first("aaaa bbbb cccc", 6), "aaaa bbbb \ncccc");
    CHECK_EQ_STR(test, lines_first("aaaa bbbb\u00a0cccc", 6), "aaaa bbbb\u00a0\ncccc");
}

static void t_a_long_word_breaks_where_the_line_is_full(ctest_t *test) {
    CHECK_EQ_STR(test, lines_first("aaaaaaaaaaaaaaaaaaaaaaaa", 6), "aaaaaaaaaa\naaaaaaaaaa\naaaa");
    CHECK_EQ_STR(test, lines_first("mmmmmmmmmm", 6), "mmmmm\nmmmmm");
    CHECK_EQ_STR(test, lines_first("VVVVVVVVVV", 6), "VVVVVVVV\nVV");
    CHECK_EQ_STR(test, lines_first("aa mmmmmmmmmm", 6), "aa \nmmmmm\nmmmmm");
}

static void t_a_line_is_measured_again_after_its_end_moved(ctest_t *test) {
    CHECK_EQ_STR(test, lines_first("aaa mmmmaaaaaaaa", 6), "aaa \nmmmmaa\naaaaaa");
}

static void t_many_spaces_do_not_make_an_endless_line(ctest_t *test) {
    CHECK_EQ_STR(test, lines_first("aaaaaaaaaa      b", 6), "aaaaaaaaaa  \n    b");
}

static void t_line_ends_stay_where_they_are(ctest_t *test) {
    CHECK_EQ_STR(test, lines_first("one\ntwo\nthree", 40), "one\ntwo\nthree");
    CHECK_EQ_STR(test, lines_first("one\n", 40), "one");
    CHECK_EQ_STR(test, lines_first("one\n\ntwo", 40), "one\n\ntwo");
    CHECK_EQ_STR(test, lines_first("one\r\ntwo", 40), "refused");
}

static void t_a_piece_has_at_most_21_lines(ctest_t *test) {
    CHECK(test, screenframe_kit_part(lines_repeat("line\n", 50), 40, 1, &lines_part));
    CHECK_EQ_U64(test, lines_part.piece_count, 3);
    CHECK_EQ_U64(test, lines_in(lines_part.pieces[0]), 21);
    CHECK_EQ_U64(test, lines_in(lines_part.pieces[1]), 21);
    CHECK_EQ_U64(test, lines_in(lines_part.pieces[2]), 8);
}

static void t_an_empty_line_begins_a_piece_and_never_ends_one(ctest_t *test) {
    CHECK(test, lines_of("one\ntwo\nthree\nfour\n\nfive\n\nsix", 40));
    CHECK_EQ_U64(test, lines_part.piece_count, 1);
    CHECK(test, lines_of("1\n2\n3\n4\n5\n6\n7\n8\n9\n10\n\n12\n13\n\n\n16", 40));
    CHECK_EQ_U64(test, lines_part.piece_count, 2);
    CHECK_EQ_STR(test, screenframe_kit_piece(&lines_part, 0), "1\n2\n3\n4\n5\n6\n7\n8\n9\n10\n\n12\n13");
    CHECK_EQ_STR(test, screenframe_kit_piece(&lines_part, 1), "\n\n16");
}

static void t_a_part_has_at_most_2000_bytes(ctest_t *test) {
    core_str_t words = lines_repeat("a", SCREENFRAME_TEXT_MAX);
    size_t together = 0;
    CHECK(test, screenframe_kit_part(words, 40, 1, &lines_part));
    uint32_t parts = lines_part.parts;
    for (uint32_t number = 1; number <= parts; number++) {
        size_t bytes = 0;
        CHECK(test, screenframe_kit_part(words, 40, number, &lines_part));
        for (uint32_t piece = 0; piece < lines_part.piece_count; piece++) bytes += lines_part.pieces[piece].len + 1;
        for (uint32_t piece = 0; piece < lines_part.piece_count; piece++) together += lines_part.pieces[piece].len + 1 - lines_in(lines_part.pieces[piece]);
        CHECK(test, bytes <= SCREENFRAME_PART_BYTES);
        CHECK_EQ_U64(test, lines_part.parts, parts);
    }
    CHECK_EQ_U64(test, together, words.len);
    CHECK(test, !screenframe_kit_part(words, 40, parts + 1, &lines_part));
    CHECK(test, !screenframe_kit_part(words, 40, 0, &lines_part));
}

static void t_a_part_has_at_most_64_pieces(ctest_t *test) {
    CHECK(test, screenframe_kit_part(lines_repeat("\n", SCREENFRAME_PART_PIECES * SCREENFRAME_PIECE_LINES + 1), 40, 1, &lines_part));
    CHECK_EQ_U64(test, lines_part.piece_count, SCREENFRAME_PART_PIECES);
    CHECK_EQ_U64(test, lines_part.parts, 2);
}

static void t_a_width_that_was_not_told_is_refused(ctest_t *test) {
    CHECK(test, !lines_of("one", 0));
    CHECK(test, !lines_of("one", SCREENFRAME_LINE_LEAST - 1));
    CHECK(test, lines_of("one", SCREENFRAME_LINE_LEAST));
    CHECK(test, lines_of("one", SCREENFRAME_LINE_MOST));
    CHECK(test, !lines_of("one", SCREENFRAME_LINE_MOST + 1));
}

static void t_what_cannot_be_shown_has_no_lines(ctest_t *test) {
    static const screenframe_part nothing;
    CHECK(test, !lines_of("Party \U0001f389", 40));
    CHECK(test, memcmp(&lines_part, &nothing, sizeof nothing) == 0);
    CHECK(test, !lines_of("a\u200bb", 40));
    CHECK(test, !lines_of("", 40));
    CHECK(test, screenframe_kit_part(lines_repeat("a", SCREENFRAME_TEXT_MAX), 40, 1, &lines_part));
    CHECK(test, !screenframe_kit_part(lines_repeat("a", SCREENFRAME_TEXT_MAX + 1), 40, 1, &lines_part));
}

static void t_a_room_too_small_gives_nothing_back(ctest_t *test) {
    static char bytes[16];
    core_buf_t room;
    screenframe_text text = {.words = core_str_from_cstr("Doors at ten, not before."),
                             .letters = screenframe_kit_letters("regular"),
                             .line = 40,
                             .part = 1};
    (void)core_buf_init(&room, bytes, sizeof bytes);
    core_buf_put_str(&room, core_str_from_cstr("kept"));
    CHECK(test, !screenframe_text_part(&text, &room, &lines_part));
    CHECK_EQ_U64(test, lines_part.piece_count, 0);
    CHECK_EQ_STR(test, core_buf_cstr(&room), "kept");
}

static void t_a_room_for_one_piece_of_two_gives_nothing_back(ctest_t *test) {
    static char bytes[36];
    core_buf_t room;
    screenframe_text text = {.words = core_str_from_cstr("1\n2\n3\n4\n5\n6\n7\n8\n9\n10\n11\n12\n\nfour five"),
                             .letters = screenframe_kit_letters("regular"),
                             .line = 40,
                             .part = 1};
    (void)core_buf_init(&room, bytes, sizeof bytes);
    core_buf_put_str(&room, core_str_from_cstr("kept"));
    CHECK(test, !screenframe_text_part(&text, &room, &lines_part));
    CHECK_EQ_U64(test, lines_part.piece_count, 0);
    CHECK_EQ_STR(test, core_buf_cstr(&room), "kept");
}

static void t_a_text_is_long_from_22_half_lines_on(ctest_t *test) {
    screenframe_letters letters = screenframe_kit_letters("regular");
    CHECK(test, !screenframe_long(&letters, core_str_from_cstr(""), 40));
    CHECK(test, !screenframe_long(&letters, lines_repeat("a\n", 21), 40));
    CHECK(test, screenframe_long(&letters, lines_repeat("a\n", 22), 40));
    CHECK(test, !screenframe_long(&letters, lines_repeat("m", 21 * 19), 40));
    CHECK(test, screenframe_long(&letters, lines_repeat("m", 21 * 19 + 1), 40));
}

CTEST_SUITE("screenframe_lines", {"a_short_text_stays_as_it_is", t_a_short_text_stays_as_it_is},
            {"lines_break_after_a_space", t_lines_break_after_a_space},
            {"a_long_word_breaks_where_the_line_is_full", t_a_long_word_breaks_where_the_line_is_full},
            {"a_line_is_measured_again_after_its_end_moved", t_a_line_is_measured_again_after_its_end_moved},
            {"many_spaces_do_not_make_an_endless_line", t_many_spaces_do_not_make_an_endless_line},
            {"line_ends_stay_where_they_are", t_line_ends_stay_where_they_are},
            {"a_piece_has_at_most_21_lines", t_a_piece_has_at_most_21_lines},
            {"an_empty_line_begins_a_piece_and_never_ends_one", t_an_empty_line_begins_a_piece_and_never_ends_one},
            {"a_part_has_at_most_2000_bytes", t_a_part_has_at_most_2000_bytes},
            {"a_part_has_at_most_64_pieces", t_a_part_has_at_most_64_pieces},
            {"a_width_that_was_not_told_is_refused", t_a_width_that_was_not_told_is_refused},
            {"what_cannot_be_shown_has_no_lines", t_what_cannot_be_shown_has_no_lines},
            {"a_room_too_small_gives_nothing_back", t_a_room_too_small_gives_nothing_back},
            {"a_room_for_one_piece_of_two_gives_nothing_back", t_a_room_for_one_piece_of_two_gives_nothing_back},
            {"a_text_is_long_from_22_half_lines_on", t_a_text_is_long_from_22_half_lines_on})
