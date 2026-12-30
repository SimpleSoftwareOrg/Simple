#include "ctest/ctest.h"
#include "lib/view/screenasks/tests/screenasks_kit.h"

static screenasks_book people_book;

static uint32_t people_seed(uint64_t person, uint32_t turn) {
    return (uint32_t)person * 100u + turn;
}

static void people_fill(ctest_t *test, uint64_t persons) {
    for (uint32_t turn = 0; turn < SCREENASKS_PERSON_MAX; turn++) {
        for (uint64_t person = 1; person <= persons; person++) {
            CHECK_EQ_U64(test, screenasks_kit_open(&people_book, people_seed(person, turn), person, turn), SCREENASKS_OPENED);
        }
    }
}

static uint32_t people_there(uint64_t persons, uint64_t after) {
    uint32_t count = 0;
    for (uint64_t person = 1; person <= persons; person++) {
        for (uint32_t turn = 0; turn < SCREENASKS_PERSON_MAX; turn++) {
            if (screenasks_kit_there(&people_book, people_seed(person, turn), person, after)) count++;
        }
    }
    return count;
}

static void t_another_person_s_press_does_nothing_at_all(ctest_t *test) {
    screenasks_press press = screenasks_kit_press(1, SCREENASKS_KIT_ROBIN, 1000);
    screenasks_number fresh = screenasks_kit_number(2);
    static screenasks_question held;
    CHECK_EQ_U64(test, screenasks_kit_open(&people_book, 1, SCREENASKS_KIT_ASH, 0), SCREENASKS_OPENED);
    CHECK_EQ_U64(test, screenasks_yes(&people_book, &press, &held), SCREENASKS_GONE);
    CHECK_EQ_U64(test, screenasks_next(&people_book, &press, &fresh, &held), SCREENASKS_GONE);
    CHECK_EQ_U64(test, screenasks_no(&people_book, &press, &held), SCREENASKS_GONE);
    CHECK(test, screenasks_kit_same(&held, &(screenasks_question){0}));
    CHECK(test, !screenasks_look(&people_book, &press, &held));
    CHECK(test, screenasks_kit_same(&held, &(screenasks_question){0}));
    screenasks_close(&people_book, &press);
    press = screenasks_kit_press(1, SCREENASKS_KIT_ASH, 1500);
    CHECK_EQ_U64(test, screenasks_yes(&people_book, &press, &held), SCREENASKS_DONE);
}

static void t_every_byte_of_the_number_counts(ctest_t *test) {
    screenasks_question held;
    CHECK_EQ_U64(test, screenasks_kit_open(&people_book, 1, SCREENASKS_KIT_ASH, 0), SCREENASKS_OPENED);
    for (uint32_t place = 0; place < SCREENASKS_NUMBER_BYTES; place++) {
        screenasks_press press = screenasks_kit_press(1, SCREENASKS_KIT_ASH, 5000);
        press.number.bytes[place] ^= 0x10u;
        CHECK_EQ_U64(test, screenasks_yes(&people_book, &press, &held), SCREENASKS_GONE);
    }
    CHECK(test, screenasks_kit_there(&people_book, 1, SCREENASKS_KIT_ASH, 5000));
}

static void t_the_ninth_question_ends_the_person_s_oldest(ctest_t *test) {
    people_fill(test, 2);
    CHECK_EQ_U64(test, screenasks_kit_open(&people_book, 900, 1, 10), SCREENASKS_OPENED);
    CHECK(test, !screenasks_kit_there(&people_book, people_seed(1, 0), 1, 10));
    CHECK(test, screenasks_kit_there(&people_book, people_seed(1, 1), 1, 10));
    CHECK(test, screenasks_kit_there(&people_book, 900, 1, 10));
    CHECK_EQ_U64(test, people_there(2, 10), 15);
    CHECK_EQ_U64(test, screenasks_kit_open(&people_book, 901, 1, 10), SCREENASKS_OPENED);
    CHECK(test, !screenasks_kit_there(&people_book, people_seed(1, 1), 1, 10));
    CHECK_EQ_U64(test, people_there(2, 10), 14);
}

static void t_the_oldest_is_the_first_asked_also_in_one_millisecond(ctest_t *test) {
    screenasks_press press = screenasks_kit_press(3, SCREENASKS_KIT_ASH, 0);
    screenasks_question held;
    for (uint32_t seed = 1; seed <= SCREENASKS_PERSON_MAX; seed++) {
        CHECK_EQ_U64(test, screenasks_kit_open(&people_book, seed, SCREENASKS_KIT_ASH, 0), SCREENASKS_OPENED);
    }
    CHECK_EQ_U64(test, screenasks_no(&people_book, &press, &held), SCREENASKS_DONE);
    CHECK_EQ_U64(test, screenasks_kit_open(&people_book, 9, SCREENASKS_KIT_ASH, 0), SCREENASKS_OPENED);
    CHECK_EQ_U64(test, screenasks_kit_open(&people_book, 10, SCREENASKS_KIT_ASH, 0), SCREENASKS_OPENED);
    CHECK_EQ_U64(test, screenasks_kit_open(&people_book, 11, SCREENASKS_KIT_ASH, 0), SCREENASKS_OPENED);
    CHECK(test, !screenasks_kit_there(&people_book, 1, SCREENASKS_KIT_ASH, 0) && !screenasks_kit_there(&people_book, 2, SCREENASKS_KIT_ASH, 0));
    CHECK(test, screenasks_kit_there(&people_book, 4, SCREENASKS_KIT_ASH, 0) && screenasks_kit_there(&people_book, 9, SCREENASKS_KIT_ASH, 0));
}

static void t_a_ninth_person_is_refused_and_nobody_loses_a_question(ctest_t *test) {
    people_fill(test, 8);
    CHECK_EQ_U64(test, screenasks_kit_open(&people_book, 900, 9, 100), SCREENASKS_FULL);
    CHECK(test, !screenasks_kit_there(&people_book, 900, 9, 100));
    CHECK_EQ_U64(test, people_there(8, 100), 64);
    CHECK_EQ_U64(test, screenasks_kit_open(&people_book, 901, 3, 100), SCREENASKS_OPENED);
    CHECK_EQ_U64(test, people_there(8, 100), 63);
    screenasks_question question = screenasks_kit_question(3, 1);
    CHECK_EQ_U64(test, screenasks_open(&people_book, &question, &(screenasks_number){0}, SCREENASKS_KIT_START + 100), SCREENASKS_UNSOUND);
    CHECK_EQ_U64(test, people_there(8, 100), 63);
}

static void t_a_full_book_takes_a_question_for_a_person_s_own_oldest(ctest_t *test) {
    people_fill(test, 7);
    for (uint32_t seed = 1; seed <= 7; seed++) {
        CHECK_EQ_U64(test, screenasks_kit_open(&people_book, seed, 8, 10), SCREENASKS_OPENED);
    }
    CHECK_EQ_U64(test, screenasks_kit_open(&people_book, 50, 9, 10), SCREENASKS_OPENED);
    CHECK_EQ_U64(test, screenasks_kit_open(&people_book, 51, 9, 10), SCREENASKS_OPENED);
    CHECK(test, !screenasks_kit_there(&people_book, 50, 9, 10) && screenasks_kit_there(&people_book, 51, 9, 10));
    CHECK_EQ_U64(test, people_there(7, 100), 56);
    for (uint32_t seed = 1; seed <= 7; seed++) CHECK(test, screenasks_kit_there(&people_book, seed, 8, 10));
}

static void t_old_questions_make_room_by_themselves(ctest_t *test) {
    people_fill(test, 8);
    CHECK_EQ_U64(test, screenasks_kit_open(&people_book, 900, 9, 300000), SCREENASKS_FULL);
    CHECK_EQ_U64(test, screenasks_kit_open(&people_book, 900, 9, 300001), SCREENASKS_OPENED);
    CHECK_EQ_U64(test, people_there(8, 300001), 56);
}

CTEST_SUITE("screenasks_people", {"another_person_s_press_does_nothing_at_all", t_another_person_s_press_does_nothing_at_all},
            {"every_byte_of_the_number_counts", t_every_byte_of_the_number_counts},
            {"the_ninth_question_ends_the_person_s_oldest", t_the_ninth_question_ends_the_person_s_oldest},
            {"the_oldest_is_the_first_asked_also_in_one_millisecond", t_the_oldest_is_the_first_asked_also_in_one_millisecond},
            {"a_ninth_person_is_refused_and_nobody_loses_a_question", t_a_ninth_person_is_refused_and_nobody_loses_a_question},
            {"a_full_book_takes_a_question_for_a_person_s_own_oldest", t_a_full_book_takes_a_question_for_a_person_s_own_oldest},
            {"old_questions_make_room_by_themselves", t_old_questions_make_room_by_themselves})
