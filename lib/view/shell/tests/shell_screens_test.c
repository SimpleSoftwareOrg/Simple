#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/shell/tests/shell_kit.h"

static shell_screens screens_before;

static void t_a_new_screen_has_the_standard_and_a_free_name(ctest_t *test) {
    shell_kit *kit = shell_kit_begin();
    CHECK_EQ_U64(test, kit->screens.revision, 1);
    CHECK_EQ_I64(test, shell_kit_change("close cost"), SHELL_DONE);
    CHECK_EQ_I64(test, shell_kit_change("screen new"), SHELL_DONE);
    CHECK_EQ_STR(test, kit->screens.rows[2].name, "Screen 2");
    CHECK_EQ_STR(test, shell_kit_layout(2), "tabs(runs,cost)");
    CHECK_EQ_U64(test, kit->screens.open, 2);
    CHECK_EQ_I64(test, shell_kit_change("screen new"), SHELL_DONE);
    CHECK_EQ_STR(test, kit->screens.rows[3].name, "Screen 3");
    CHECK_EQ_I64(test, shell_kit_change("screen open 1"), SHELL_DONE);
    CHECK_EQ_I64(test, shell_kit_change("screen copy"), SHELL_DONE);
    CHECK_EQ_STR(test, kit->screens.rows[4].name, "Runs 2");
    CHECK_EQ_STR(test, shell_kit_layout(4), "tabs(runs)");
    CHECK_EQ_U64(test, kit->screens.revision, 6);
}

static void t_a_long_name_is_cut_at_a_whole_letter(ctest_t *test) {
    shell_kit *kit = shell_kit_begin();
    CHECK_EQ_I64(test, shell_kit_name("abcdefghijklmnopqrstuvwxyzabcdef"), SHELL_DONE);
    CHECK_EQ_I64(test, shell_kit_change("screen copy"), SHELL_DONE);
    CHECK_EQ_STR(test, kit->screens.rows[2].name, "abcdefghijklmnopqrstuvwxyzabcd 2");
    CHECK_EQ_I64(test, shell_kit_name("abcdefghijklmnopqrstuvwxyzabc\xd0\xb6"), SHELL_DONE);
    CHECK_EQ_I64(test, shell_kit_change("screen copy"), SHELL_DONE);
    CHECK_EQ_STR(test, kit->screens.rows[3].name, "abcdefghijklmnopqrstuvwxyzabc 2");
}

static void t_a_long_emoji_name_is_cut_validly(ctest_t *test) {
    static const char family[] = "abcdefghijklmnopqrstu\xf0\x9f\x91\xa8\xe2\x80\x8d\xf0\x9f\x91\xa9";
    static const char family_copy[] = "abcdefghijklmnopqrstu\xf0\x9f\x91\xa8 2";
    static const char keycap[] = "abcdefghijklmnopqrstuvwxy1\xef\xb8\x8f\xe2\x83\xa3";
    static const char keycap_copy[] = "abcdefghijklmnopqrstuvwxy1 2";
    shell_kit *kit = shell_kit_begin();
    CHECK_EQ_I64(test, shell_kit_name(family), SHELL_DONE);
    CHECK_EQ_I64(test, shell_kit_change("screen copy"), SHELL_DONE);
    CHECK_EQ_STR(test, kit->screens.rows[2].name, family_copy);
    CHECK_EQ_I64(test, shell_kit_show(), A2UI_VIEW_OK);
    CHECK_EQ_STR(test, shell_kit_data("/shell/open"), "\"abcdefghijklmnopqrstu\xf0\x9f\x91\xa8 2\"");
    CHECK_EQ_I64(test, shell_kit_name(family_copy), SHELL_TAKEN);
    CHECK_EQ_I64(test, shell_kit_name(keycap), SHELL_DONE);
    CHECK_EQ_I64(test, shell_kit_change("screen copy"), SHELL_DONE);
    CHECK_EQ_STR(test, kit->screens.rows[3].name, keycap_copy);
    CHECK_EQ_I64(test, shell_kit_name(keycap_copy), SHELL_TAKEN);
}

static void t_a_ninth_screen_is_refused(ctest_t *test) {
    shell_kit *kit = shell_kit_begin();
    for (uint32_t count = 2; count < SHELL_SCREENS_MAX; count++) CHECK_EQ_I64(test, shell_kit_change("screen copy"), SHELL_DONE);
    screens_before = kit->screens;
    CHECK_EQ_I64(test, shell_kit_change("screen new"), SHELL_FULL);
    CHECK_EQ_I64(test, shell_kit_change("screen copy"), SHELL_FULL);
    CHECK_EQ_MEM(test, &kit->screens, sizeof kit->screens, &screens_before, sizeof screens_before);
}

static void t_the_last_screen_cannot_be_closed(ctest_t *test) {
    shell_kit *kit = shell_kit_begin();
    CHECK_EQ_I64(test, shell_kit_change("screen close"), SHELL_DONE);
    CHECK_EQ_STR(test, kit->screens.rows[0].name, "Money");
    CHECK_EQ_I64(test, shell_kit_change("screen close"), SHELL_LAST);
    CHECK_EQ_U64(test, kit->screens.count, 1);
}

static void t_a_closed_screen_comes_back_as_it_was(ctest_t *test) {
    shell_kit *kit = shell_kit_begin();
    CHECK_EQ_I64(test, shell_kit_change("close cost"), SHELL_DONE);
    screens_before = kit->screens;
    CHECK_EQ_I64(test, shell_kit_change("screen close"), SHELL_DONE);
    CHECK_EQ_STR(test, kit->screens.said_line, "Runs");
    CHECK_EQ_I64(test, shell_kit_change("undo"), SHELL_DONE);
    CHECK_EQ_U64(test, kit->screens.open, 0);
    CHECK_EQ_MEM(test, kit->screens.rows, sizeof kit->screens.rows, screens_before.rows, sizeof screens_before.rows);
    CHECK_EQ_I64(test, shell_kit_change("undo"), SHELL_DONE);
    CHECK_EQ_STR(test, shell_kit_layout(0), "tabs(runs,cost)");
    CHECK_EQ_I64(test, shell_kit_change("undo"), SHELL_NO_STEP);
}

static void t_an_old_press_is_refused(ctest_t *test) {
    static const char *const changes[] = {"undo", "standard", "close cost", "screen new", "screen close", "screen open 2"};
    shell_kit *kit = shell_kit_begin();
    CHECK_EQ_I64(test, shell_kit_change("open cost"), SHELL_DONE);
    screens_before = kit->screens;
    for (size_t index = 0; index < sizeof changes / sizeof *changes; index++) {
        CHECK_EQ_I64(test, shell_kit_wish(core_str_from_cstr(changes[index]), 1), SHELL_OLD);
        CHECK_EQ_I64(test, shell_kit_wish(core_str_from_cstr(changes[index]), 3), SHELL_OLD);
    }
    CHECK_EQ_MEM(test, &kit->screens, sizeof kit->screens, &screens_before, sizeof screens_before);
}

static void t_a_press_from_another_screen_is_old(ctest_t *test) {
    shell_kit *kit = shell_kit_begin();
    CHECK_EQ_I64(test, shell_kit_change("screen open 2"), SHELL_DONE);
    CHECK_EQ_U64(test, kit->screens.rows[0].history.revision, kit->screens.rows[1].history.revision);
    CHECK_EQ_I64(test, shell_kit_wish(core_str_from_cstr("add runs"), 1), SHELL_OLD);
    CHECK_EQ_STR(test, shell_kit_layout(1), "tabs(cost)");
}

static void t_what_is_not_known_is_refused(ctest_t *test) {
    static const char *const changes[] = {"",           "screen ",      "screen",        "screen fly",     "screen open 1", "screen open 3",
                                          "screen open", "screen open 0", "screen open 9", "screen open 02", "screen close ", "add spare",
                                          "close alarms", "fly",         " undo"};
    shell_kit *kit = shell_kit_begin();
    screens_before = kit->screens;
    for (size_t index = 0; index < sizeof changes / sizeof *changes; index++) {
        CHECK_EQ_I64(test, shell_kit_change(changes[index]), SHELL_REFUSED);
    }
    CHECK_EQ_MEM(test, &kit->screens, sizeof kit->screens, &screens_before, sizeof screens_before);
}

static void t_without_screens_every_press_is_refused(ctest_t *test) {
    static const char *const changes[] = {"screen name", "screen close", "screen new",  "screen copy", "screen open 1",
                                          "undo",        "standard",     "add runs",    "open runs",   "close runs"};
    shell_kit *kit = shell_kit_begin();
    CHECK(test, !shell_begin(&kit->screens, &(shell_standards){.rows = kit->standards}, NULL));
    CHECK_EQ_I64(test, shell_kit_show(), A2UI_VIEW_BAD_ARG);
    screens_before = kit->screens;
    CHECK_EQ_I64(test, shell_kit_name("Night"), SHELL_REFUSED);
    for (size_t index = 0; index < sizeof changes / sizeof *changes; index++) {
        CHECK_EQ_I64(test, shell_kit_change(changes[index]), SHELL_REFUSED);
    }
    CHECK_EQ_MEM(test, &kit->screens, sizeof kit->screens, &screens_before, sizeof screens_before);
}

static void t_a_name_is_checked(ctest_t *test) {
    static const char *const names[] = {"", " a", "a ", "a\nb", "a\x7f", "abcdefghijklmnopqrstuvwxyzabcdefg", "a\xff", "a\xe2\x80\x8bz"};
    shell_kit *kit = shell_kit_begin();
    for (size_t index = 0; index < sizeof names / sizeof *names; index++) CHECK_EQ_I64(test, shell_kit_name(names[index]), SHELL_BAD_NAME);
    CHECK_EQ_I64(test, shell_kit_name("Money"), SHELL_TAKEN);
    CHECK_EQ_I64(test, shell_kit_name("Runs"), SHELL_TAKEN);
    CHECK_EQ_I64(test, shell_kit_name("Night shift"), SHELL_DONE);
    CHECK_EQ_STR(test, kit->screens.rows[0].name, "Night shift");
    CHECK_EQ_U64(test, kit->screens.revision, 2);
}

static void t_the_words_stay_with_their_step(ctest_t *test) {
    char line[] = "share 1 5aa";
    shell_kit *kit = shell_kit_begin();
    CHECK_EQ_I64(test, shell_kit_change("move cost right ."), SHELL_DONE);
    for (uint32_t change = 1; change <= 20; change++) {
        line[9] = "0123456789"[change / 10];
        line[10] = "0123456789"[change % 10];
        CHECK_EQ_I64(test, shell_kit_change(line), SHELL_DONE);
    }
    for (uint32_t change = 20; change > 20 - LAYOUTHISTORY_STEPS_MAX; change--) {
        line[9] = "0123456789"[change / 10];
        line[10] = "0123456789"[change % 10];
        CHECK_EQ_I64(test, shell_kit_change("undo"), SHELL_DONE);
        CHECK_EQ_STR(test, kit->screens.said_line, line);
    }
    CHECK_EQ_I64(test, shell_kit_change("undo"), SHELL_NO_STEP);
    CHECK(test, kit->screens.rows[0].own);
}

CTEST_SUITE("shell_screens",
            {"a_new_screen_has_the_standard_and_a_free_name", t_a_new_screen_has_the_standard_and_a_free_name},
            {"a_long_name_is_cut_at_a_whole_letter", t_a_long_name_is_cut_at_a_whole_letter},
            {"a_long_emoji_name_is_cut_validly", t_a_long_emoji_name_is_cut_validly},
            {"a_ninth_screen_is_refused", t_a_ninth_screen_is_refused},
            {"the_last_screen_cannot_be_closed", t_the_last_screen_cannot_be_closed},
            {"a_closed_screen_comes_back_as_it_was", t_a_closed_screen_comes_back_as_it_was},
            {"an_old_press_is_refused", t_an_old_press_is_refused},
            {"a_press_from_another_screen_is_old", t_a_press_from_another_screen_is_old},
            {"what_is_not_known_is_refused", t_what_is_not_known_is_refused},
            {"without_screens_every_press_is_refused", t_without_screens_every_press_is_refused},
            {"a_name_is_checked", t_a_name_is_checked},
            {"the_words_stay_with_their_step", t_the_words_stay_with_their_step})
