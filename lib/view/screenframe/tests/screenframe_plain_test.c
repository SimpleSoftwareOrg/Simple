#include "ctest/ctest.h"
#include "lib/view/screenframe/tests/screenframe_kit.h"

enum { PLAIN_BYTES = 256 };

static char plain_bytes[PLAIN_BYTES];

static const char *plain_with(const screenframe_letters *letters, const char *text, bool *lost) {
    core_buf_t out;
    if (!core_buf_init(&out, plain_bytes, sizeof plain_bytes)) return "";
    *lost = screenframe_plain(letters, core_str_from_cstr(text), &out);
    return core_buf_cstr(&out);
}

static void plain_check(ctest_t *test, const char *text, const char *shown, bool lost) {
    bool said = !lost;
    screenframe_letters letters = screenframe_kit_letters("regular");
    CHECK_EQ_STR(test, plain_with(&letters, text, &said), shown);
    CHECK(test, said == lost);
}

static void t_words_that_the_fonts_have_stay_byte_for_byte(ctest_t *test) {
    plain_check(test, "Lantern Night, 22:00", "Lantern Night, 22:00", false);
    plain_check(test, "\u0424\u0435\u043d\u0435\u0440\u0438 \u2013 22:00\nten\u00a0lamps",
                "\u0424\u0435\u043d\u0435\u0440\u0438 \u2013 22:00\nten\u00a0lamps", false);
    plain_check(test, "", "", false);
}

static void t_a_run_of_unknown_signs_becomes_one(ctest_t *test) {
    plain_check(test, "Fern \U0001f389", "Fern ?", true);
    plain_check(test, "Fern \U0001f389\U0001f389\U0001f1e7 Ash", "Fern ? Ash", true);
    plain_check(test, "\U0001f468\u200d\U0001f469\u200d\U0001f467", "?", true);
    plain_check(test, "\U0001f389 \U0001f389", "? ?", true);
    plain_check(test, "cut \xd0", "cut ?", true);
    plain_check(test, "tab\there", "tab?here", true);
}

static void t_signs_nobody_sees_are_left_out(ctest_t *test) {
    plain_check(test, "a\u200bb\u202ec", "abc", false);
    plain_check(test, "Fern\ufe0f", "Fern", false);
}

static void t_without_a_list_of_signs_the_words_stand(ctest_t *test) {
    screenframe_letters letters = screenframe_kit_letters("nobody");
    bool lost = true;
    CHECK_EQ_STR(test, plain_with(&letters, "Fern \U0001f389", &lost), "Fern \U0001f389");
    CHECK(test, !lost);
}

static void plain_list(screenframe_signs *signs, uint32_t point) {
    static const uint64_t half = 500;
    *signs = *screenframe_kit_letters("regular").signs;
    uint32_t span = signs->faces[0].span_start + signs->faces[0].span_count - 1;
    signs->spans[span] = (screenframe_span){.first = point, .count = 1, .start = signs->spans[span].start};
    signs->widths[signs->spans[span].start] = half;
}

static void t_a_sign_that_the_list_names_passes_with_what_belongs_to_it(ctest_t *test) {
    static screenframe_signs signs;
    screenframe_letters letters = screenframe_kit_letters("regular");
    bool lost = true;
    letters.signs = &signs;
    plain_list(&signs, 0x2764);
    CHECK_EQ_STR(test, plain_with(&letters, "\u2764\ufe0f", &lost), "\u2764\ufe0f");
    CHECK(test, !lost);
    CHECK_EQ_STR(test, plain_with(&letters, "\u2764\U0001f389", &lost), "\u2764?");
    CHECK(test, lost);
}

static void t_the_box_stands_where_the_fonts_have_it(ctest_t *test) {
    static screenframe_signs signs;
    screenframe_letters letters = screenframe_kit_letters("regular");
    bool lost = false;
    letters.signs = &signs;
    plain_list(&signs, 0x25a1);
    CHECK_EQ_STR(test, plain_with(&letters, "\U0001f389", &lost), "\u25a1");
    CHECK(test, lost);
}

CTEST_SUITE("screenframe_plain", {"words_that_the_fonts_have_stay_byte_for_byte", t_words_that_the_fonts_have_stay_byte_for_byte},
            {"a_run_of_unknown_signs_becomes_one", t_a_run_of_unknown_signs_becomes_one},
            {"signs_nobody_sees_are_left_out", t_signs_nobody_sees_are_left_out},
            {"without_a_list_of_signs_the_words_stand", t_without_a_list_of_signs_the_words_stand},
            {"a_sign_that_the_list_names_passes_with_what_belongs_to_it", t_a_sign_that_the_list_names_passes_with_what_belongs_to_it},
            {"the_box_stands_where_the_fonts_have_it", t_the_box_stands_where_the_fonts_have_it})
