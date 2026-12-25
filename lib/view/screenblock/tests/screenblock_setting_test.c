#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/view/screenblock/screenblock_drawn.h"

enum { SETTING_BYTES = 256 };

static const char *const setting_choices[] = {"always", "line", "never"};
static const screenblock_setting setting_rows = {.key = "rows", .title = "How many", .counting_word = "books", .first = "8",
                                                 .least = 3, .most = 40, .step = 1, .kind = SCREENBLOCK_NUMBER};
static const screenblock_setting setting_days = {.key = "days", .title = "How far", .counting_word = "days", .first = "7",
                                                 .least = 7, .most = 28, .step = 7, .kind = SCREENBLOCK_NUMBER};
static const screenblock_setting setting_show = {.key = "show", .title = "Show", .first = "always", .choices = setting_choices, .choice_count = 3,
                                                 .kind = SCREENBLOCK_CHOICE};
static const screenblock_setting setting_shelf = {.key = "shelf", .title = "Which shelf", .first = "1", .read = "library.shelves",
                                                  .kind = SCREENBLOCK_FROM_READ};

static char setting_place[SETTING_BYTES];

static const char *setting_said(const screenblock_setting *setting, const char *value) {
    core_buf_t sentence;
    if (!core_buf_init(&sentence, setting_place, sizeof setting_place)) return "no place";
    bool taken = screenblock_setting_takes(setting, core_str_from_cstr(value), &sentence);
    if (core_buf_len(&sentence) == 0) return taken ? "taken" : "refused without a word";
    return taken ? "taken with a word" : core_buf_cstr(&sentence);
}

static void t_a_number_out_of_range_is_refused_with_its_sentence(ctest_t *test) {
    static const char *const bad[] = {"2", "41", "08", "", "-3", "3.5", "many", "18446744073709551619"};
    CHECK_EQ_STR(test, setting_said(&setting_rows, "3"), "taken");
    CHECK_EQ_STR(test, setting_said(&setting_rows, "40"), "taken");
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) {
        CHECK_EQ_STR(test, setting_said(&setting_rows, bad[index]), "\"How many\" takes 3 to 40 books.");
    }
}

static void t_a_number_between_two_steps_is_refused_with_its_sentence(ctest_t *test) {
    CHECK_EQ_STR(test, setting_said(&setting_days, "14"), "taken");
    CHECK_EQ_STR(test, setting_said(&setting_days, "28"), "taken");
    CHECK_EQ_STR(test, setting_said(&setting_days, "8"), "\"How far\" takes 7 to 28 days, in steps of 7.");
    CHECK_EQ_STR(test, setting_said(&setting_days, "35"), "\"How far\" takes 7 to 28 days, in steps of 7.");
}

static void t_a_value_that_is_no_choice_is_refused_with_its_sentence(ctest_t *test) {
    CHECK_EQ_STR(test, setting_said(&setting_show, "never"), "taken");
    CHECK_EQ_STR(test, setting_said(&setting_show, "Always"), "\"Show\" takes always, line or never.");
    CHECK_EQ_STR(test, setting_said(&setting_show, ""), "\"Show\" takes always, line or never.");
}

static void t_a_value_from_a_read_is_one_word_of_at_most_48_bytes(ctest_t *test) {
    CHECK_EQ_STR(test, setting_said(&setting_shelf, "123456789012345678901234567890123456789012345678"), "taken");
    CHECK_EQ_STR(test, setting_said(&setting_shelf, "1234567890123456789012345678901234567890123456789"),
                 "\"Which shelf\" takes one entry of its list.");
    CHECK_EQ_STR(test, setting_said(&setting_shelf, "two words"), "\"Which shelf\" takes one entry of its list.");
}

static bool setting_unsound(screenblock_setting setting) {
    return core_str_eq(core_str_from_cstr(setting_said(&setting, "8")), core_str_from_cstr("refused without a word"));
}

static void t_a_setting_that_is_not_sound_takes_nothing(ctest_t *test) {
    screenblock_setting setting = setting_rows;
    setting.first = "41";
    CHECK(test, setting_unsound(setting));
    setting = setting_rows;
    setting.counting_word = NULL;
    CHECK(test, setting_unsound(setting));
    setting = setting_rows;
    setting.step = 0;
    CHECK(test, setting_unsound(setting));
    setting = setting_rows;
    setting.least = 40;
    CHECK(test, setting_unsound(setting));
    setting = setting_rows;
    setting.kind = 4;
    CHECK(test, setting_unsound(setting));
    setting = setting_rows;
    setting.title = "12345678901234567890123456789012345678901";
    CHECK(test, setting_unsound(setting));
    setting = setting_show;
    setting.choice_count = 1;
    CHECK(test, setting_unsound(setting));
    setting = setting_shelf;
    setting.read = NULL;
    CHECK(test, setting_unsound(setting));
}

CTEST_SUITE("screenblock_setting",
            {"a_number_out_of_range_is_refused_with_its_sentence", t_a_number_out_of_range_is_refused_with_its_sentence},
            {"a_number_between_two_steps_is_refused_with_its_sentence", t_a_number_between_two_steps_is_refused_with_its_sentence},
            {"a_value_that_is_no_choice_is_refused_with_its_sentence", t_a_value_that_is_no_choice_is_refused_with_its_sentence},
            {"a_value_from_a_read_is_one_word_of_at_most_48_bytes", t_a_value_from_a_read_is_one_word_of_at_most_48_bytes},
            {"a_setting_that_is_not_sound_takes_nothing", t_a_setting_that_is_not_sound_takes_nothing})
