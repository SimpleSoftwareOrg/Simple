#include "ctest/ctest.h"
#include "lib/view/screenasks/tests/screenasks_kit.h"

static screenasks_book yes_book;
static const screenasks_question yes_nothing;

static screenasks_answer yes_at(uint32_t seed, uint64_t person, uint64_t after) {
    screenasks_press press = screenasks_kit_press(seed, person, after);
    screenasks_question held;
    return screenasks_yes(&yes_book, &press, &held);
}

static void t_yes_gives_back_what_was_asked(ctest_t *test) {
    screenasks_question asked = screenasks_kit_question(SCREENASKS_KIT_ASH, 1);
    screenasks_press press = screenasks_kit_press(1, SCREENASKS_KIT_ASH, 4000);
    screenasks_question held;
    CHECK_EQ_U64(test, screenasks_kit_open(&yes_book, 1, SCREENASKS_KIT_ASH, 0), SCREENASKS_OPENED);
    CHECK_EQ_U64(test, screenasks_yes(&yes_book, &press, &held), SCREENASKS_DONE);
    CHECK(test, screenasks_kit_same(&held, &asked));
}

static void t_yes_works_once(ctest_t *test) {
    CHECK_EQ_U64(test, screenasks_kit_open(&yes_book, 1, SCREENASKS_KIT_ASH, 0), SCREENASKS_OPENED);
    CHECK_EQ_U64(test, yes_at(1, SCREENASKS_KIT_ASH, 2000), SCREENASKS_DONE);
    CHECK_EQ_U64(test, yes_at(1, SCREENASKS_KIT_ASH, 2000), SCREENASKS_GONE);
    CHECK_EQ_U64(test, yes_at(1, SCREENASKS_KIT_ASH, 9000), SCREENASKS_GONE);
    CHECK(test, !screenasks_kit_there(&yes_book, 1, SCREENASKS_KIT_ASH, 2000));
}

static void t_yes_counts_from_one_and_a_half_seconds(ctest_t *test) {
    CHECK_EQ_U64(test, screenasks_kit_open(&yes_book, 1, SCREENASKS_KIT_ASH, 0), SCREENASKS_OPENED);
    CHECK_EQ_U64(test, screenasks_kit_open(&yes_book, 2, SCREENASKS_KIT_ASH, 0), SCREENASKS_OPENED);
    CHECK_EQ_U64(test, yes_at(1, SCREENASKS_KIT_ASH, 1499), SCREENASKS_EARLY);
    CHECK_EQ_U64(test, yes_at(2, SCREENASKS_KIT_ASH, 1500), SCREENASKS_DONE);
}

static void t_an_early_yes_starts_the_wait_again(ctest_t *test) {
    CHECK_EQ_U64(test, screenasks_kit_open(&yes_book, 1, SCREENASKS_KIT_ASH, 0), SCREENASKS_OPENED);
    CHECK_EQ_U64(test, yes_at(1, SCREENASKS_KIT_ASH, 1000), SCREENASKS_EARLY);
    CHECK_EQ_U64(test, yes_at(1, SCREENASKS_KIT_ASH, 2499), SCREENASKS_EARLY);
    CHECK_EQ_U64(test, yes_at(1, SCREENASKS_KIT_ASH, 3998), SCREENASKS_EARLY);
    CHECK_EQ_U64(test, yes_at(1, SCREENASKS_KIT_ASH, 5498), SCREENASKS_DONE);
}

static void t_tapping_once_a_second_never_says_yes(ctest_t *test) {
    CHECK_EQ_U64(test, screenasks_kit_open(&yes_book, 1, SCREENASKS_KIT_ASH, 0), SCREENASKS_OPENED);
    for (uint64_t after = 1000; after <= SCREENASKS_LIFE_MS; after += 1000) {
        CHECK_EQ_U64(test, yes_at(1, SCREENASKS_KIT_ASH, after), SCREENASKS_EARLY);
    }
    CHECK_EQ_U64(test, yes_at(1, SCREENASKS_KIT_ASH, SCREENASKS_LIFE_MS + 1500), SCREENASKS_GONE);
}

static void t_yes_ends_five_minutes_after_the_question(ctest_t *test) {
    CHECK_EQ_U64(test, screenasks_kit_open(&yes_book, 1, SCREENASKS_KIT_ASH, 0), SCREENASKS_OPENED);
    CHECK_EQ_U64(test, screenasks_kit_open(&yes_book, 2, SCREENASKS_KIT_ASH, 0), SCREENASKS_OPENED);
    CHECK(test, screenasks_kit_there(&yes_book, 2, SCREENASKS_KIT_ASH, 300000));
    CHECK(test, !screenasks_kit_there(&yes_book, 2, SCREENASKS_KIT_ASH, 300001));
    CHECK_EQ_U64(test, yes_at(1, SCREENASKS_KIT_ASH, 300000), SCREENASKS_DONE);
    CHECK_EQ_U64(test, yes_at(2, SCREENASKS_KIT_ASH, 300001), SCREENASKS_GONE);
    CHECK_EQ_U64(test, yes_at(2, SCREENASKS_KIT_ASH, 200000), SCREENASKS_GONE);
}

static void t_a_question_without_yes_never_says_yes(ctest_t *test) {
    screenasks_question question = screenasks_kit_question(SCREENASKS_KIT_ASH, 1);
    screenasks_number number = screenasks_kit_number(1);
    screenasks_press press = screenasks_kit_press(1, SCREENASKS_KIT_ASH, 5000);
    static screenasks_question held;
    held = question;
    question.offers_yes = false;
    CHECK_EQ_U64(test, screenasks_open(&yes_book, &question, &number, SCREENASKS_KIT_START), SCREENASKS_OPENED);
    CHECK_EQ_U64(test, screenasks_yes(&yes_book, &press, &held), SCREENASKS_GONE);
    CHECK(test, screenasks_kit_same(&held, &yes_nothing));
    CHECK_EQ_U64(test, yes_at(1, SCREENASKS_KIT_ASH, 9000), SCREENASKS_GONE);
    CHECK(test, !screenasks_kit_there(&yes_book, 1, SCREENASKS_KIT_ASH, 9000));
}

static void t_no_needs_no_wait_and_ends_the_question(ctest_t *test) {
    screenasks_question asked = screenasks_kit_question(SCREENASKS_KIT_ASH, 1);
    screenasks_press press = screenasks_kit_press(1, SCREENASKS_KIT_ASH, 0);
    static screenasks_question held;
    CHECK_EQ_U64(test, screenasks_kit_open(&yes_book, 1, SCREENASKS_KIT_ASH, 0), SCREENASKS_OPENED);
    CHECK_EQ_U64(test, screenasks_no(&yes_book, &press, &held), SCREENASKS_DONE);
    CHECK(test, screenasks_kit_same(&held, &asked));
    CHECK_EQ_U64(test, screenasks_no(&yes_book, &press, &held), SCREENASKS_GONE);
    CHECK(test, screenasks_kit_same(&held, &yes_nothing));
    CHECK_EQ_U64(test, yes_at(1, SCREENASKS_KIT_ASH, 5000), SCREENASKS_GONE);
}

static void t_a_restart_forgets_every_question(ctest_t *test) {
    CHECK_EQ_U64(test, screenasks_kit_open(&yes_book, 1, SCREENASKS_KIT_ASH, 0), SCREENASKS_OPENED);
    yes_book = (screenasks_book){0};
    CHECK_EQ_U64(test, yes_at(1, SCREENASKS_KIT_ASH, 5000), SCREENASKS_GONE);
}

CTEST_SUITE("screenasks_yes", {"yes_gives_back_what_was_asked", t_yes_gives_back_what_was_asked},
            {"yes_works_once", t_yes_works_once},
            {"yes_counts_from_one_and_a_half_seconds", t_yes_counts_from_one_and_a_half_seconds},
            {"an_early_yes_starts_the_wait_again", t_an_early_yes_starts_the_wait_again},
            {"tapping_once_a_second_never_says_yes", t_tapping_once_a_second_never_says_yes},
            {"yes_ends_five_minutes_after_the_question", t_yes_ends_five_minutes_after_the_question},
            {"a_question_without_yes_never_says_yes", t_a_question_without_yes_never_says_yes},
            {"no_needs_no_wait_and_ends_the_question", t_no_needs_no_wait_and_ends_the_question},
            {"a_restart_forgets_every_question", t_a_restart_forgets_every_question})
