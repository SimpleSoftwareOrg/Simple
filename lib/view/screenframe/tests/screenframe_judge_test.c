#include "ctest/ctest.h"
#include "lib/view/screenframe/tests/screenframe_kit.h"

typedef struct judge_case {
    const char *text;
    screenframe_showing showing;
    uint8_t reserved[4];
} judge_case;

static void judge_all(ctest_t *test, const judge_case *cases, size_t count) {
    for (size_t index = 0; index < count; index++) {
        if (screenframe_kit_judge(cases[index].text) != cases[index].showing) CHECK_EQ_STR(test, cases[index].text, "judged otherwise");
        CHECK_EQ_U64(test, screenframe_kit_judge(cases[index].text), cases[index].showing);
    }
}

static void t_plain_words_are_shown(ctest_t *test) {
    static const judge_case cases[] = {
        {.text = "Lantern Night, 22:00", .showing = SCREENFRAME_SHOWN},
        {.text = "\u0424\u0435\u043d\u0435\u0440\u0438 \u2013 22:00", .showing = SCREENFRAME_SHOWN},
        {.text = "one\ntwo\n\nthree\n", .showing = SCREENFRAME_SHOWN},
        {.text = "ten\u00a0lamps", .showing = SCREENFRAME_SHOWN},
        {.text = "thin\u2009, wide\u3000and\u1680odd", .showing = SCREENFRAME_SHOWN},
        {.text = "", .showing = SCREENFRAME_SHOWN},
    };
    judge_all(test, cases, sizeof cases / sizeof *cases);
}

static void t_what_is_not_listed_cannot_be_shown(ctest_t *test) {
    static const judge_case cases[] = {
        {.text = "Party \U0001f389", .showing = SCREENFRAME_CANNOT}, {.text = "Party \u2764\ufe0f", .showing = SCREENFRAME_CANNOT},
        {.text = "\U0001f468\u200d\U0001f469\u200d\U0001f467", .showing = SCREENFRAME_CANNOT}, {.text = "\U0001f1e7\U0001f1ec", .showing = SCREENFRAME_CANNOT},
        {.text = "\u2713 done", .showing = SCREENFRAME_CANNOT}, {.text = "\U0001d400", .showing = SCREENFRAME_CANNOT},
        {.text = "tab\there", .showing = SCREENFRAME_CANNOT}, {.text = "lone\rreturn", .showing = SCREENFRAME_CANNOT},
        {.text = "one\r\ntwo", .showing = SCREENFRAME_CANNOT}, {.text = "one\vtwo\fthree", .showing = SCREENFRAME_CANNOT},
        {.text = "thin\u202fspace", .showing = SCREENFRAME_CANNOT},
        {.text = "end\r", .showing = SCREENFRAME_CANNOT}, {.text = "\x7f", .showing = SCREENFRAME_CANNOT},
        {.text = "\x01", .showing = SCREENFRAME_CANNOT}, {.text = "cut \xd0", .showing = SCREENFRAME_CANNOT},
        {.text = "\xff", .showing = SCREENFRAME_CANNOT}, {.text = "\xed\xa0\x80", .showing = SCREENFRAME_CANNOT},
    };
    judge_all(test, cases, sizeof cases / sizeof *cases);
}

static void t_marks_and_right_to_left_are_refused_though_listed(ctest_t *test) {
    static const judge_case cases[] = {
        {.text = "e\u0300", .showing = SCREENFRAME_CANNOT},
        {.text = "e\u0302", .showing = SCREENFRAME_CANNOT},
        {.text = "\u0430\u0483", .showing = SCREENFRAME_CANNOT},
        {.text = "\u05d0\u05d1", .showing = SCREENFRAME_CANNOT},
    };
    judge_all(test, cases, sizeof cases / sizeof *cases);
}

static void t_hidden_signs_are_called_hidden(ctest_t *test) {
    static const judge_case cases[] = {
        {.text = "a\u200bb", .showing = SCREENFRAME_HIDDEN}, {.text = "a\u202eb", .showing = SCREENFRAME_HIDDEN},
        {.text = "soft\u00adhyphen", .showing = SCREENFRAME_HIDDEN}, {.text = "a\u200db", .showing = SCREENFRAME_HIDDEN},
        {.text = "a\ufe0f", .showing = SCREENFRAME_HIDDEN}, {.text = "\ufeffstart", .showing = SCREENFRAME_HIDDEN},
        {.text = "\u2764\ufe0f\ufe0f", .showing = SCREENFRAME_HIDDEN}, {.text = "\U0001f389 and a\u2060b", .showing = SCREENFRAME_HIDDEN},
        {.text = "\U0001f389\t\u200b", .showing = SCREENFRAME_HIDDEN}, {.text = "\xc2\x85", .showing = SCREENFRAME_HIDDEN},
        {.text = "one\u2028two", .showing = SCREENFRAME_HIDDEN}, {.text = "one\u2029two", .showing = SCREENFRAME_HIDDEN},
    };
    judge_all(test, cases, sizeof cases / sizeof *cases);
}

static void t_the_second_lock_is_the_list_of_blanks(ctest_t *test) {
    CHECK_EQ_U64(test, screenframe_kit_judge("\u2191"), SCREENFRAME_SHOWN);
    CHECK_EQ_U64(test, screenframe_kit_judge("\u2192"), SCREENFRAME_HIDDEN);
    CHECK_EQ_U64(test, screenframe_kit_judge("\u2193"), SCREENFRAME_HIDDEN);
}

static void t_keycaps_and_plain_signs_with_a_look_are_honest(ctest_t *test) {
    static const judge_case cases[] = {
        {.text = "1\ufe0f\u20e3", .showing = SCREENFRAME_CANNOT}, {.text = "a #\ufe0f\u20e3 b", .showing = SCREENFRAME_CANNOT},
        {.text = "1\u20e3", .showing = SCREENFRAME_CANNOT}, {.text = "Lamps\u2122\ufe0f", .showing = SCREENFRAME_CANNOT},
        {.text = "\u00a9\ufe0f", .showing = SCREENFRAME_CANNOT}, {.text = "1\ufe0f", .showing = SCREENFRAME_HIDDEN},
        {.text = "a\ufe0f\u20e3", .showing = SCREENFRAME_HIDDEN}, {.text = "1\ufe0f\ufe0f\u20e3", .showing = SCREENFRAME_HIDDEN},
        {.text = "\ufe0f\u20e3", .showing = SCREENFRAME_HIDDEN}, {.text = "\u2122\ufe0f\ufe0f", .showing = SCREENFRAME_HIDDEN},
    };
    judge_all(test, cases, sizeof cases / sizeof *cases);
}

static void t_only_three_flags_made_of_tags_are_honest(ctest_t *test) {
    static const judge_case cases[] = {
        {.text = "\U0001f3f4\U000e0067\U000e0062\U000e0065\U000e006e\U000e0067\U000e007f", .showing = SCREENFRAME_CANNOT},
        {.text = "a \U0001f3f4\U000e0067\U000e0062\U000e0073\U000e0063\U000e0074\U000e007f b", .showing = SCREENFRAME_CANNOT},
        {.text = "\U0001f3f4\U000e0067\U000e0062\U000e0077\U000e006c\U000e0073\U000e007f", .showing = SCREENFRAME_CANNOT},
        {.text = "\U0001f3f4\U000e0067\U000e0062\U000e0065\U000e006e\U000e007f", .showing = SCREENFRAME_HIDDEN},
        {.text = "\U0001f3f4\U000e0067\U000e0062\U000e0065\U000e006e\U000e0067\U000e0067\U000e007f", .showing = SCREENFRAME_HIDDEN},
        {.text = "\U0001f3f4\U000e0067\U000e0062\U000e0065\U000e006e\U000e0067\U000e007f\U000e0061", .showing = SCREENFRAME_HIDDEN},
        {.text = "\U0001f3f4\U000e0067\U000e0062\U000e0065\U000e006e\U000e0067", .showing = SCREENFRAME_HIDDEN},
        {.text = "\U000e0067\U000e0062\U000e0065\U000e006e\U000e0067\U000e007f", .showing = SCREENFRAME_HIDDEN},
        {.text = "\U0001f389\U000e0067\U000e0062\U000e0065\U000e006e\U000e0067\U000e007f", .showing = SCREENFRAME_HIDDEN},
    };
    judge_all(test, cases, sizeof cases / sizeof *cases);
}

static void t_each_weight_has_its_own_list(ctest_t *test) {
    screenframe_letters strong = screenframe_kit_letters("strong");
    CHECK_EQ_U64(test, screenframe_judge(&strong, core_str_from_cstr("Lantern")), SCREENFRAME_SHOWN);
    CHECK_EQ_U64(test, screenframe_judge(&strong, core_str_from_cstr("\u0424\u0435\u043d\u0435\u0440\u0438")), SCREENFRAME_CANNOT);
}

static void t_without_a_list_nothing_is_shown(ctest_t *test) {
    screenframe_letters letters = screenframe_kit_letters("regular");
    letters.of_this_page = false;
    CHECK_EQ_U64(test, screenframe_judge(&letters, core_str_from_cstr("Lantern")), SCREENFRAME_CANNOT);
    CHECK_EQ_U64(test, screenframe_judge(&letters, core_str_from_cstr("")), SCREENFRAME_CANNOT);
    CHECK_EQ_U64(test, screenframe_judge(&letters, core_str_from_cstr("a\u200bb")), SCREENFRAME_HIDDEN);
    CHECK_EQ_U64(test, screenframe_judge(&(screenframe_letters){0}, core_str_from_cstr(" ")), SCREENFRAME_CANNOT);
}

static void t_a_zero_byte_is_refused(ctest_t *test) {
    screenframe_letters letters = screenframe_kit_letters("regular");
    CHECK_EQ_U64(test, screenframe_judge(&letters, (core_str_t){.ptr = "a\0b", .len = 3}), SCREENFRAME_CANNOT);
}

static void t_a_text_of_spaces_only_is_empty(ctest_t *test) {
    screenframe_letters letters = screenframe_kit_letters("regular");
    CHECK(test, screenframe_empty(&letters, core_str_from_cstr("")));
    CHECK(test, screenframe_empty(&letters, core_str_from_cstr(" \t\n\u00a0\u2003\u3000")));
    CHECK(test, !screenframe_empty(&letters, core_str_from_cstr("  a")));
    CHECK(test, !screenframe_empty(&letters, core_str_from_cstr("  \xff")));
    letters.signs = NULL;
    CHECK(test, screenframe_empty(&letters, core_str_from_cstr(" \u00a0")));
    CHECK(test, !screenframe_empty(&letters, core_str_from_cstr("\u2003")));
}

CTEST_SUITE("screenframe_judge", {"plain_words_are_shown", t_plain_words_are_shown},
            {"what_is_not_listed_cannot_be_shown", t_what_is_not_listed_cannot_be_shown},
            {"marks_and_right_to_left_are_refused_though_listed", t_marks_and_right_to_left_are_refused_though_listed},
            {"hidden_signs_are_called_hidden", t_hidden_signs_are_called_hidden},
            {"the_second_lock_is_the_list_of_blanks", t_the_second_lock_is_the_list_of_blanks},
            {"keycaps_and_plain_signs_with_a_look_are_honest", t_keycaps_and_plain_signs_with_a_look_are_honest},
            {"only_three_flags_made_of_tags_are_honest", t_only_three_flags_made_of_tags_are_honest},
            {"each_weight_has_its_own_list", t_each_weight_has_its_own_list},
            {"without_a_list_nothing_is_shown", t_without_a_list_nothing_is_shown},
            {"a_zero_byte_is_refused", t_a_zero_byte_is_refused},
            {"a_text_of_spaces_only_is_empty", t_a_text_of_spaces_only_is_empty})
