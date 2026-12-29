#include "ctest/ctest.h"
#include "lib/view/screenasks/tests/screenasks_kit.h"

static screenasks_book parts_book;

static screenasks_question parts_open(ctest_t *test, uint32_t seed, uint8_t parts) {
    screenasks_question question = screenasks_kit_question(SCREENASKS_KIT_ASH, seed);
    screenasks_number number = screenasks_kit_number(seed);
    question.parts = parts;
    CHECK_EQ_U64(test, screenasks_open(&parts_book, &question, &number, SCREENASKS_KIT_START), SCREENASKS_OPENED);
    return question;
}

static screenasks_answer parts_next(uint32_t seed, uint32_t fresh_seed, uint64_t after, screenasks_question *held) {
    screenasks_press press = screenasks_kit_press(seed, SCREENASKS_KIT_ASH, after);
    screenasks_number fresh = screenasks_kit_number(fresh_seed);
    return screenasks_next(&parts_book, &press, &fresh, held);
}

static screenasks_answer parts_yes(uint32_t seed, uint64_t after) {
    screenasks_press press = screenasks_kit_press(seed, SCREENASKS_KIT_ASH, after);
    screenasks_question held;
    return screenasks_yes(&parts_book, &press, &held);
}

static void t_yes_stands_only_behind_every_part(ctest_t *test) {
    screenasks_question asked = parts_open(test, 1, 3);
    static screenasks_question held;
    CHECK_EQ_U64(test, parts_next(1, 2, 1500, &held), SCREENASKS_DONE);
    asked.part = 2;
    CHECK(test, screenasks_kit_same(&held, &asked));
    CHECK_EQ_U64(test, parts_next(2, 3, 3000, &held), SCREENASKS_DONE);
    asked.part = 3;
    CHECK(test, screenasks_kit_same(&held, &asked));
    CHECK_EQ_U64(test, parts_yes(3, 4500), SCREENASKS_DONE);
}

static void t_yes_before_the_last_part_ends_the_question(ctest_t *test) {
    screenasks_question held;
    parts_open(test, 1, 2);
    CHECK_EQ_U64(test, parts_yes(1, 5000), SCREENASKS_GONE);
    CHECK_EQ_U64(test, parts_next(1, 2, 9000, &held), SCREENASKS_GONE);
    parts_open(test, 3, 3);
    CHECK_EQ_U64(test, parts_next(3, 4, 5000, &held), SCREENASKS_DONE);
    CHECK_EQ_U64(test, parts_yes(4, 9000), SCREENASKS_GONE);
}

static void t_the_number_before_dies_with_next(ctest_t *test) {
    static screenasks_question held;
    parts_open(test, 1, 2);
    CHECK_EQ_U64(test, parts_next(1, 2, 2000, &held), SCREENASKS_DONE);
    CHECK_EQ_U64(test, parts_next(1, 3, 2000, &held), SCREENASKS_GONE);
    CHECK(test, screenasks_kit_same(&held, &(screenasks_question){0}));
    CHECK(test, !screenasks_kit_there(&parts_book, 1, SCREENASKS_KIT_ASH, 2000));
    CHECK(test, !screenasks_kit_there(&parts_book, 3, SCREENASKS_KIT_ASH, 2000));
    CHECK(test, screenasks_kit_there(&parts_book, 2, SCREENASKS_KIT_ASH, 2000));
}

static void t_next_waits_like_yes_and_every_part_waits_anew(ctest_t *test) {
    static screenasks_question held;
    parts_open(test, 1, 2);
    CHECK_EQ_U64(test, parts_next(1, 2, 1499, &held), SCREENASKS_EARLY);
    CHECK(test, screenasks_kit_same(&held, &(screenasks_question){0}));
    CHECK(test, !screenasks_kit_there(&parts_book, 2, SCREENASKS_KIT_ASH, 1499));
    CHECK_EQ_U64(test, parts_next(1, 2, 2998, &held), SCREENASKS_EARLY);
    CHECK_EQ_U64(test, parts_next(1, 2, 4498, &held), SCREENASKS_DONE);
    CHECK_EQ_U64(test, parts_yes(2, 5997), SCREENASKS_EARLY);
    CHECK_EQ_U64(test, parts_yes(2, 7497), SCREENASKS_DONE);
}

static void t_every_part_has_its_own_five_minutes(ctest_t *test) {
    screenasks_question held;
    parts_open(test, 1, 2);
    CHECK_EQ_U64(test, parts_next(1, 2, 299000, &held), SCREENASKS_DONE);
    CHECK_EQ_U64(test, parts_yes(2, 599000), SCREENASKS_DONE);
    parts_open(test, 3, 2);
    CHECK_EQ_U64(test, parts_next(3, 4, 300001, &held), SCREENASKS_GONE);
    CHECK(test, !screenasks_kit_there(&parts_book, 4, SCREENASKS_KIT_ASH, 300001));
}

static void t_there_is_no_next_after_the_last_part(ctest_t *test) {
    screenasks_question held;
    parts_open(test, 1, 1);
    CHECK_EQ_U64(test, parts_next(1, 2, 5000, &held), SCREENASKS_GONE);
    CHECK(test, !screenasks_kit_there(&parts_book, 1, SCREENASKS_KIT_ASH, 5000));
    CHECK(test, !screenasks_kit_there(&parts_book, 2, SCREENASKS_KIT_ASH, 5000));
}

static void t_next_with_an_empty_or_known_number_ends_the_question(ctest_t *test) {
    screenasks_press press = screenasks_kit_press(1, SCREENASKS_KIT_ASH, 5000);
    screenasks_question held;
    parts_open(test, 1, 2);
    parts_open(test, 9, 1);
    CHECK_EQ_U64(test, screenasks_next(&parts_book, &press, &(screenasks_number){0}, &held), SCREENASKS_GONE);
    CHECK(test, !screenasks_kit_there(&parts_book, 1, SCREENASKS_KIT_ASH, 5000));
    parts_open(test, 2, 2);
    CHECK_EQ_U64(test, parts_next(2, 9, 5000, &held), SCREENASKS_GONE);
    CHECK(test, !screenasks_kit_there(&parts_book, 2, SCREENASKS_KIT_ASH, 5000));
    parts_open(test, 3, 2);
    CHECK_EQ_U64(test, parts_next(3, 3, 5000, &held), SCREENASKS_GONE);
    CHECK(test, !screenasks_kit_there(&parts_book, 3, SCREENASKS_KIT_ASH, 5000));
    CHECK_EQ_U64(test, parts_yes(9, 5000), SCREENASKS_DONE);
}

static void t_a_next_part_is_the_person_s_newest_question(ctest_t *test) {
    screenasks_question held;
    parts_open(test, 1, 2);
    for (uint32_t seed = 11; seed <= 17; seed++) parts_open(test, seed, 1);
    CHECK_EQ_U64(test, parts_next(1, 2, 5000, &held), SCREENASKS_DONE);
    CHECK_EQ_U64(test, screenasks_kit_open(&parts_book, 18, SCREENASKS_KIT_ASH, 5000), SCREENASKS_OPENED);
    CHECK(test, screenasks_kit_there(&parts_book, 2, SCREENASKS_KIT_ASH, 5000));
    CHECK(test, !screenasks_kit_there(&parts_book, 11, SCREENASKS_KIT_ASH, 5000));
}

CTEST_SUITE("screenasks_parts", {"yes_stands_only_behind_every_part", t_yes_stands_only_behind_every_part},
            {"yes_before_the_last_part_ends_the_question", t_yes_before_the_last_part_ends_the_question},
            {"the_number_before_dies_with_next", t_the_number_before_dies_with_next},
            {"next_waits_like_yes_and_every_part_waits_anew", t_next_waits_like_yes_and_every_part_waits_anew},
            {"every_part_has_its_own_five_minutes", t_every_part_has_its_own_five_minutes},
            {"there_is_no_next_after_the_last_part", t_there_is_no_next_after_the_last_part},
            {"next_with_an_empty_or_known_number_ends_the_question", t_next_with_an_empty_or_known_number_ends_the_question},
            {"a_next_part_is_the_person_s_newest_question", t_a_next_part_is_the_person_s_newest_question})
