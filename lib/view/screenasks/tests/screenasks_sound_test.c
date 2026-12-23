#include "ctest/ctest.h"
#include "lib/view/screenasks/tests/screenasks_kit.h"

static screenasks_book sound_book;

static screenasks_opened sound_try(const screenasks_question *question, uint32_t seed) {
    screenasks_number number = screenasks_kit_number(seed);
    return screenasks_open(&sound_book, question, &number, SCREENASKS_KIT_START);
}

static void sound_refused(ctest_t *test, const screenasks_question *question) {
    CHECK_EQ_U64(test, sound_try(question, 1), SCREENASKS_UNSOUND);
    CHECK(test, !screenasks_kit_there(&sound_book, 1, question->person, 0));
}

static void t_an_unsound_question_is_not_opened(ctest_t *test) {
    screenasks_question question = screenasks_kit_question(0, 1);
    sound_refused(test, &question);
    question = screenasks_kit_question(SCREENASKS_KIT_ASH, 1);
    question.part = 0;
    sound_refused(test, &question);
    question.part = 1;
    question.parts = 0;
    sound_refused(test, &question);
    question.part = 2;
    question.parts = 3;
    sound_refused(test, &question);
    question.part = 1;
    question.parts = SCREENASKS_PARTS_MAX + 1;
    sound_refused(test, &question);
    question.parts = SCREENASKS_PARTS_MAX;
    question.argument_bytes = SCREENASKS_ARGUMENT_MAX + 1;
    sound_refused(test, &question);
    question.argument_bytes = SCREENASKS_ARGUMENT_MAX;
    CHECK_EQ_U64(test, sound_try(&question, 50), SCREENASKS_OPENED);
}

static void t_an_empty_number_is_never_a_question(ctest_t *test) {
    screenasks_question question = screenasks_kit_question(SCREENASKS_KIT_ASH, 1);
    screenasks_press press = {.person = SCREENASKS_KIT_ASH, .now = SCREENASKS_KIT_START + 5000};
    screenasks_question held;
    CHECK_EQ_U64(test, screenasks_open(&sound_book, &question, &(screenasks_number){0}, SCREENASKS_KIT_START), SCREENASKS_UNSOUND);
    CHECK_EQ_U64(test, screenasks_yes(&sound_book, &press, &held), SCREENASKS_GONE);
    CHECK(test, !screenasks_look(&sound_book, &press, &held));
    press.person = 0;
    CHECK_EQ_U64(test, screenasks_yes(&sound_book, &press, &held), SCREENASKS_GONE);
    CHECK_EQ_U64(test, screenasks_no(&sound_book, &press, &held), SCREENASKS_GONE);
    CHECK(test, !screenasks_look(&sound_book, &press, &held));
    press.now = 5000;
    CHECK(test, !screenasks_look(&sound_book, &press, &held));
    CHECK_EQ_U64(test, screenasks_no(&sound_book, &press, &held), SCREENASKS_GONE);
}

static void t_a_number_that_is_open_is_not_given_twice(ctest_t *test) {
    CHECK_EQ_U64(test, screenasks_kit_open(&sound_book, 1, SCREENASKS_KIT_ASH, 0), SCREENASKS_OPENED);
    CHECK_EQ_U64(test, screenasks_kit_open(&sound_book, 1, SCREENASKS_KIT_ROBIN, 0), SCREENASKS_UNSOUND);
    CHECK_EQ_U64(test, screenasks_kit_open(&sound_book, 1, SCREENASKS_KIT_ASH, 0), SCREENASKS_UNSOUND);
    CHECK(test, screenasks_kit_there(&sound_book, 1, SCREENASKS_KIT_ASH, 0));
    CHECK(test, !screenasks_kit_there(&sound_book, 1, SCREENASKS_KIT_ROBIN, 0));
}

static void t_a_refused_question_ends_no_other(ctest_t *test) {
    for (uint32_t seed = 1; seed <= SCREENASKS_PERSON_MAX; seed++) {
        CHECK_EQ_U64(test, screenasks_kit_open(&sound_book, seed, SCREENASKS_KIT_ASH, 0), SCREENASKS_OPENED);
    }
    CHECK_EQ_U64(test, screenasks_kit_open(&sound_book, 5, SCREENASKS_KIT_ASH, 0), SCREENASKS_UNSOUND);
    for (uint32_t seed = 1; seed <= SCREENASKS_PERSON_MAX; seed++) CHECK(test, screenasks_kit_there(&sound_book, seed, SCREENASKS_KIT_ASH, 0));
}

static void t_a_clock_that_runs_backwards_ends_the_question(ctest_t *test) {
    screenasks_question held;
    screenasks_press before = screenasks_kit_press(1, SCREENASKS_KIT_ASH, 0);
    before.now--;
    CHECK_EQ_U64(test, screenasks_kit_open(&sound_book, 1, SCREENASKS_KIT_ASH, 0), SCREENASKS_OPENED);
    CHECK(test, !screenasks_look(&sound_book, &before, &held));
    CHECK_EQ_U64(test, screenasks_yes(&sound_book, &before, &held), SCREENASKS_GONE);
    CHECK(test, !screenasks_kit_there(&sound_book, 1, SCREENASKS_KIT_ASH, 5000));
    CHECK_EQ_U64(test, screenasks_kit_open(&sound_book, 2, SCREENASKS_KIT_ASH, 0), SCREENASKS_OPENED);
    before = screenasks_kit_press(2, SCREENASKS_KIT_ASH, 1000);
    CHECK_EQ_U64(test, screenasks_yes(&sound_book, &before, &held), SCREENASKS_EARLY);
    before = screenasks_kit_press(2, SCREENASKS_KIT_ASH, 999);
    CHECK_EQ_U64(test, screenasks_yes(&sound_book, &before, &held), SCREENASKS_GONE);
}

static void t_the_ends_of_the_clock_are_no_way_around(ctest_t *test) {
    screenasks_question question = screenasks_kit_question(SCREENASKS_KIT_ASH, 1);
    screenasks_press press = screenasks_kit_press(1, SCREENASKS_KIT_ASH, 0);
    screenasks_question held;
    CHECK_EQ_U64(test, screenasks_open(&sound_book, &question, &press.number, UINT64_MAX - 1000), SCREENASKS_OPENED);
    press.now = UINT64_MAX;
    CHECK_EQ_U64(test, screenasks_yes(&sound_book, &press, &held), SCREENASKS_EARLY);
    press.now = 5000;
    CHECK_EQ_U64(test, screenasks_yes(&sound_book, &press, &held), SCREENASKS_GONE);
    CHECK_EQ_U64(test, screenasks_open(&sound_book, &question, &press.number, 0), SCREENASKS_OPENED);
    press.now = 1500;
    CHECK_EQ_U64(test, screenasks_yes(&sound_book, &press, &held), SCREENASKS_DONE);
}

static void t_looking_changes_nothing(ctest_t *test) {
    screenasks_question asked = screenasks_kit_question(SCREENASKS_KIT_ASH, 1);
    screenasks_press press = screenasks_kit_press(1, SCREENASKS_KIT_ASH, 1499);
    static screenasks_question held;
    CHECK_EQ_U64(test, screenasks_kit_open(&sound_book, 1, SCREENASKS_KIT_ASH, 0), SCREENASKS_OPENED);
    CHECK(test, screenasks_look(&sound_book, &press, &held));
    CHECK(test, screenasks_kit_same(&held, &asked));
    screenasks_press other = screenasks_kit_press(2, SCREENASKS_KIT_ASH, 1499);
    CHECK(test, !screenasks_look(&sound_book, &other, &held));
    CHECK(test, screenasks_kit_same(&held, &(screenasks_question){0}));
    press.now++;
    CHECK_EQ_U64(test, screenasks_yes(&sound_book, &press, &held), SCREENASKS_DONE);
}

static void t_nothing_of_an_ended_question_stays_in_memory(ctest_t *test) {
    static const screenasks_entry empty;
    screenasks_press press = screenasks_kit_press(1, SCREENASKS_KIT_ASH, 1500);
    screenasks_question held;
    CHECK_EQ_U64(test, screenasks_kit_open(&sound_book, 1, SCREENASKS_KIT_ASH, 0), SCREENASKS_OPENED);
    CHECK_EQ_U64(test, screenasks_yes(&sound_book, &press, &held), SCREENASKS_DONE);
    for (uint32_t index = 0; index < SCREENASKS_OPEN_MAX; index++) {
        CHECK_EQ_MEM(test, &sound_book.entries[index], sizeof empty, &empty, sizeof empty);
    }
}

CTEST_SUITE("screenasks_sound", {"an_unsound_question_is_not_opened", t_an_unsound_question_is_not_opened},
            {"an_empty_number_is_never_a_question", t_an_empty_number_is_never_a_question},
            {"a_number_that_is_open_is_not_given_twice", t_a_number_that_is_open_is_not_given_twice},
            {"a_refused_question_ends_no_other", t_a_refused_question_ends_no_other},
            {"a_clock_that_runs_backwards_ends_the_question", t_a_clock_that_runs_backwards_ends_the_question},
            {"the_ends_of_the_clock_are_no_way_around", t_the_ends_of_the_clock_are_no_way_around},
            {"looking_changes_nothing", t_looking_changes_nothing},
            {"nothing_of_an_ended_question_stays_in_memory", t_nothing_of_an_ended_question_stays_in_memory})
