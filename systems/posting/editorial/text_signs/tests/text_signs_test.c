#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/text_signs/text_signs.h"

static char signs_room[256];

static text_signs_found signs_look(const char *text) {
    return text_signs_look(core_str_from_cstr(text));
}

static const char *signs_clean(const char *text) {
    core_str_t cleaned = core_str_from_cstr(text);
    memset(signs_room, 0, sizeof signs_room);
    if (!text_signs_clean(&cleaned, signs_room, sizeof signs_room - 1u)) return "refused";
    return cleaned.ptr == signs_room && cleaned.len == strlen(signs_room) ? signs_room : "the text does not point into the room";
}

static void t_signs_a_plain_text_has_none(ctest_t *test) {
    static const char *const PLAIN[] = {
        "", "Doors 22:00\nEntry 10", "a  b", "\xd0\x9f\xd1\x80\xd0\xb8\xd0\xb2\xd0\xb5\xd1\x82", "a\xc2\xa0" "b", "a\xe2\x80\x89" "b",
        "a\xe2\x80\xaf" "b", "a\xe2\x81\x9f" "b", "a\xe3\x80\x80" "b", "\xe2\x9d\xa4\xef\xb8\x8f",
        "\xf0\x9f\x91\xa9\xe2\x80\x8d\xf0\x9f\x92\xbb go", "\xe2\x9d\xa4\xef\xb8\x8f\xe2\x80\x8d\xf0\x9f\x94\xa5", "\xff\x80 not UTF-8"};
    for (size_t row = 0; row < sizeof PLAIN / sizeof PLAIN[0]; row++) {
        const text_signs_found found = signs_look(PLAIN[row]);
        CHECK_EQ_U64(test, found.tabs + found.breaks + found.refused, 0u);
        CHECK_EQ_STR(test, signs_clean(PLAIN[row]), PLAIN[row]);
    }
    CHECK_EQ_U64(test, text_signs_look((core_str_t){NULL, 0}).refused, 0u);
}

static void t_signs_a_tab_and_a_line_end_are_cleaned(ctest_t *test) {
    static const char *const ROWS[][2] = {
        {"\ta", " a"}, {"a\tb", "a b"}, {"a\t", "a "}, {"\t\t", "  "}, {"free\tdrinks", "free drinks"}, {"\r\na", "\na"},
        {"a\r\nb", "a\nb"}, {"a\r\n", "a\n"}, {"a\r\n\r\nb", "a\n\nb"}, {"a\t\r\n\tb", "a \n b"}, {"a\n\r\nb", "a\n\nb"}};
    for (size_t row = 0; row < sizeof ROWS / sizeof ROWS[0]; row++) {
        CHECK_EQ_STR(test, signs_clean(ROWS[row][0]), ROWS[row][1]);
        CHECK_EQ_U64(test, signs_look(ROWS[row][0]).refused, 0u);
        CHECK_EQ_U64(test, signs_look(ROWS[row][1]).tabs + signs_look(ROWS[row][1]).breaks, 0u);
    }
    CHECK_EQ_U64(test, signs_look("ab\tc\r\n\td").tabs, 2u);
    CHECK_EQ_U64(test, signs_look("ab\tc\r\n\td").breaks, 1u);
    CHECK_EQ_U64(test, signs_look("ab\tc\r\n\td").first_at, 2u);
}

static void t_signs_every_other_unseen_sign_is_refused(ctest_t *test) {
    static const char *const SIGNS[] = {
        "\x01", "\x08", "\x0b", "\x0c", "\r", "\x0e", "\x1f", "\x7f", "\xc2\x80", "\xc2\x85", "\xc2\x9f", "\xc2\xad", "\xcd\x8f",
        "\xe2\x80\x8b", "\xe2\x80\x8c", "\xe2\x80\x8d", "\xe2\x80\x8e", "\xe2\x80\x8f", "\xe2\x80\xa8", "\xe2\x80\xa9",
        "\xe2\x80\xaa", "\xe2\x80\xae", "\xe2\x81\xa0", "\xe2\x81\xa6", "\xe2\x81\xa9", "\xe2\xa0\x80", "\xef\xb8\x8e",
        "\xef\xb8\x8f", "\xef\xbb\xbf", "\xef\xbf\xb9", "\xf3\xa0\x81\xa7"};
    static const char *const AROUND[][2] = {{"", "ab"}, {"a", "b"}, {"ab", ""}};
    char text[16];
    for (size_t row = 0; row < sizeof SIGNS / sizeof SIGNS[0]; row++) {
        for (size_t place = 0; place < 3u; place++) {
            const size_t before = strlen(AROUND[place][0]);
            (void)snprintf(text, sizeof text, "%s%s%s", AROUND[place][0], SIGNS[row], AROUND[place][1]);
            CHECK_EQ_U64(test, signs_look(text).refused, 1u);
            CHECK_EQ_U64(test, signs_look(text).refused_at, before);
            CHECK_EQ_U64(test, signs_look(text).first_at, before);
            CHECK_EQ_STR(test, signs_clean(text), "refused");
        }
    }
}

static void t_signs_the_first_refused_place_is_kept(ctest_t *test) {
    const text_signs_found found = signs_look("a\tb\r\r\nc\xe2\x80\xa8" "d\xe2\x80\xa8");
    CHECK_EQ_U64(test, found.tabs, 1u);
    CHECK_EQ_U64(test, found.breaks, 1u);
    CHECK_EQ_U64(test, found.refused, 3u);
    CHECK_EQ_U64(test, found.first_at, 1u);
    CHECK_EQ_U64(test, found.refused_at, 3u);
    CHECK_EQ_U64(test, text_signs_look((core_str_t){"a\0b", 3u}).refused_at, 1u);
    CHECK_EQ_U64(test, text_signs_look((core_str_t){"a\r\n", 2u}).breaks, 0u);
    CHECK_EQ_U64(test, text_signs_look((core_str_t){"a\r\n", 2u}).refused, 1u);
}

static void t_signs_a_room_too_short_changes_nothing(ctest_t *test) {
    static const char TEXT[] = "a\tb";
    core_str_t text = core_str_from_cstr(TEXT);
    memset(signs_room, 'x', sizeof signs_room);
    CHECK(test, !text_signs_clean(&text, signs_room, 2u));
    CHECK(test, text.ptr == TEXT && text.len == 3u && signs_room[0] == 'x');
    CHECK(test, text_signs_clean(&text, signs_room, 3u));
    CHECK(test, text.ptr == signs_room && text.len == 3u && signs_room[3] == 'x');
}

CTEST_SUITE("text_signs",
            {"a_plain_text_has_none", t_signs_a_plain_text_has_none},
            {"a_tab_and_a_line_end_are_cleaned", t_signs_a_tab_and_a_line_end_are_cleaned},
            {"every_other_unseen_sign_is_refused", t_signs_every_other_unseen_sign_is_refused},
            {"the_first_refused_place_is_kept", t_signs_the_first_refused_place_is_kept},
            {"a_room_too_short_changes_nothing", t_signs_a_room_too_short_changes_nothing})
