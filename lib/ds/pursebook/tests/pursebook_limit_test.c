#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/pursebook/pursebook.h"
#include "lib/ds/pursebook/tests/pursebook_kit.h"

enum { YEAR_DAYS = 365, UNKNOWN = 99 };

static void spends_nothing(ctest_t *test, uint64_t time_s) {
    pursebook_kit_remember();
    CHECK_EQ_U64(test, pursebook_kit_reserve_at(KIT_RUN + 1, KIT_KEY, 1, time_s), PURSEBOOK_NO_ROOM);
    CHECK(test, pursebook_kit_unchanged());
}

static void t_r4_silence_spends_no_money(ctest_t *test) {
    pursebook *book = pursebook_kit_begin();
    (void)pursebook_name(book, KIT_KEY, 0);
    for (uint64_t day = 0; day <= YEAR_DAYS; day++) spends_nothing(test, KIT_NOW + day * KIT_DAY_S);
    CHECK_EQ_U64(test, pursebook_kit_look(KIT_KEY).limit, 0);
    CHECK_EQ_U64(test, pursebook_kit_look(KIT_KEY).room, 0);
    CHECK(test, pursebook_kit_open(PURSEBOOK_ONCE) != NULL);
    (void)pursebook_kit_reserve(KIT_RUN, KIT_KEY, KIT_LIMIT);
    (void)pursebook_kit_use(KIT_RUN, 1, KIT_LIMIT);
    (void)pursebook_kit_end(KIT_RUN);
    for (uint64_t day = 0; day <= YEAR_DAYS; day++) spends_nothing(test, KIT_NOW + day * KIT_DAY_S);
}

static void t_a_once_purse_gets_only_the_difference_of_a_higher_limit(ctest_t *test) {
    CHECK(test, pursebook_kit_open(PURSEBOOK_ONCE) != NULL);
    (void)pursebook_kit_reserve(KIT_RUN, KIT_KEY, KIT_LIMIT);
    (void)pursebook_kit_use(KIT_RUN, 1, KIT_LIMIT);
    CHECK_EQ_U64(test, pursebook_kit_say(KIT_KEY, KIT_LIMIT, PURSEBOOK_ONCE, KIT_NOW), PURSEBOOK_APPLIED);
    CHECK_EQ_U64(test, pursebook_kit_look(KIT_KEY).room, 0);
    CHECK_EQ_U64(test, pursebook_kit_say(KIT_KEY, KIT_LIMIT + 5, PURSEBOOK_ONCE, KIT_NOW), PURSEBOOK_APPLIED);
    CHECK_EQ_U64(test, pursebook_kit_look(KIT_KEY).room, 5);
}

static void refuses_word(ctest_t *test, pursebook *book, const pursebook_word *word, pursebook_rc wanted) {
    pursebook_kit_remember();
    CHECK_EQ_U64(test, pursebook_limit(book, word), wanted);
    CHECK(test, pursebook_kit_unchanged());
}

static void t_only_a_whole_word_of_a_person_sets_a_limit(ctest_t *test) {
    pursebook *book = pursebook_kit_open(PURSEBOOK_MONTH);
    const pursebook_word good = {KIT_KEY, KIT_LIMIT + 1, KIT_NOW, KIT_PERSON, PURSEBOOK_MONTH};
    pursebook_word word = good;
    word.person = 0;
    refuses_word(test, book, &word, PURSEBOOK_NO_PERSON);
    word = good;
    word.purse = UNKNOWN;
    refuses_word(test, book, &word, PURSEBOOK_NO_SUCH_PURSE);
    word = good;
    word.period = PURSEBOOK_NO_PERIOD;
    refuses_word(test, book, &word, PURSEBOOK_NO_SUCH_PERIOD);
    word.period = (pursebook_period)(PURSEBOOK_ONCE + 1);
    refuses_word(test, book, &word, PURSEBOOK_NO_SUCH_PERIOD);
    word = good;
    word.time_s = 0;
    refuses_word(test, book, &word, PURSEBOOK_NO_SUCH_TIME);
    CHECK_EQ_U64(test, pursebook_limit(book, &good), PURSEBOOK_APPLIED);
    CHECK_EQ_U64(test, pursebook_kit_look(KIT_KEY).limit, KIT_LIMIT + 1);
}

static void t_the_highest_limit(ctest_t *test) {
    CHECK(test, pursebook_kit_open(PURSEBOOK_MONTH) != NULL);
    CHECK_EQ_U64(test, pursebook_kit_say(KIT_KEY, UINT64_C(1) + INT64_MAX, PURSEBOOK_MONTH, KIT_NOW), PURSEBOOK_NO_SUCH_LIMIT);
    CHECK_EQ_U64(test, pursebook_kit_say(KIT_KEY, INT64_MAX, PURSEBOOK_MONTH, KIT_NOW), PURSEBOOK_APPLIED);
    CHECK_EQ_U64(test, pursebook_kit_look(KIT_KEY).room, INT64_MAX);
}

static void t_a_lower_limit_closes_until_it_fits_again(ctest_t *test) {
    pursebook *book = pursebook_kit_open(PURSEBOOK_MONTH);
    (void)pursebook_kit_reserve(KIT_RUN, KIT_KEY, 600);
    (void)pursebook_kit_use(KIT_RUN, 1, 200);
    CHECK_EQ_U64(test, pursebook_kit_say(KIT_KEY, 600, PURSEBOOK_MONTH, KIT_NOW), PURSEBOOK_APPLIED);
    CHECK_EQ_U64(test, pursebook_kit_say(KIT_KEY, 599, PURSEBOOK_MONTH, KIT_NOW), PURSEBOOK_APPLIED_AND_CLOSED);
    CHECK_EQ_U64(test, pursebook_kit_look(KIT_KEY).state, PURSEBOOK_ABOVE_LIMIT);
    CHECK_EQ_U64(test, pursebook_kit_look(KIT_KEY).room, 0);
    CHECK_EQ_U64(test, pursebook_kit_reserve(KIT_RUN + 1, KIT_KEY, 1), PURSEBOOK_CLOSED);
    CHECK_EQ_U64(test, pursebook_kit_use(KIT_RUN, 2, 400), PURSEBOOK_APPLIED);
    CHECK_EQ_U64(test, pursebook_kit_look(KIT_KEY).used, 600);
    (void)pursebook_kit_say(KIT_KEY, 100, PURSEBOOK_MONTH, KIT_NOW);
    CHECK_EQ_U64(test, pursebook_look(book, KIT_KEY, KIT_NEW_YEAR * UINT64_C(1) * KIT_DAY_S).room, 100);
}

static void t_a_release_opens_a_purse_that_fits_again(ctest_t *test) {
    CHECK(test, pursebook_kit_open(PURSEBOOK_MONTH) != NULL);
    (void)pursebook_kit_reserve(KIT_RUN, KIT_KEY, 600);
    CHECK_EQ_U64(test, pursebook_kit_say(KIT_KEY, 50, PURSEBOOK_MONTH, KIT_NOW), PURSEBOOK_APPLIED_AND_CLOSED);
    (void)pursebook_kit_end(KIT_RUN);
    CHECK_EQ_U64(test, pursebook_kit_look(KIT_KEY).state, PURSEBOOK_OPEN);
    CHECK_EQ_U64(test, pursebook_kit_look(KIT_KEY).room, 50);
}

static void t_a_lower_limit_or_one_below_what_is_used_ends_no_overrun(ctest_t *test) {
    CHECK(test, pursebook_kit_open(PURSEBOOK_MONTH) != NULL);
    (void)pursebook_kit_reserve(KIT_RUN, KIT_KEY, 100);
    (void)pursebook_kit_use(KIT_RUN, 1, 500);
    CHECK_EQ_U64(test, pursebook_kit_say(KIT_KEY, KIT_LIMIT - 1, PURSEBOOK_MONTH, KIT_NOW), PURSEBOOK_APPLIED_AND_CLOSED);
    CHECK_EQ_U64(test, pursebook_kit_look(KIT_KEY).state, PURSEBOOK_ABOVE_RESERVATION);
    (void)pursebook_kit_say(KIT_KEY, 400, PURSEBOOK_MONTH, KIT_NOW);
    CHECK_EQ_U64(test, pursebook_kit_say(KIT_KEY, 500, PURSEBOOK_MONTH, KIT_NOW), PURSEBOOK_APPLIED_AND_CLOSED);
    CHECK_EQ_U64(test, pursebook_kit_look(KIT_KEY).state, PURSEBOOK_ABOVE_RESERVATION);
    CHECK_EQ_U64(test, pursebook_kit_say(KIT_KEY, 501, PURSEBOOK_MONTH, KIT_NOW), PURSEBOOK_APPLIED);
    CHECK_EQ_U64(test, pursebook_kit_look(KIT_KEY).room, 1);
}

static void t_a_purse_is_named_once_and_32_fit(ctest_t *test) {
    pursebook *book = pursebook_kit_begin();
    for (uint64_t purse = 1; purse <= PURSEBOOK_PURSES; purse++) {
        CHECK_EQ_U64(test, pursebook_name(book, purse, 0), PURSEBOOK_APPLIED);
    }
    pursebook_kit_remember();
    CHECK_EQ_U64(test, pursebook_name(book, PURSEBOOK_PURSES + 1, 0), PURSEBOOK_PURSES_FULL);
    CHECK_EQ_U64(test, pursebook_name(book, 0, 0), PURSEBOOK_INCOMPLETE);
    CHECK_EQ_U64(test, pursebook_name(book, PURSEBOOK_PURSES, 0), PURSEBOOK_PURSE_KNOWN);
    CHECK_EQ_U64(test, pursebook_kit_look(UNKNOWN).state, PURSEBOOK_UNKNOWN);
    CHECK(test, pursebook_kit_unchanged());
    CHECK_EQ_U64(test, pursebook_kit_say(PURSEBOOK_PURSES, 1, PURSEBOOK_ONCE, KIT_NOW), PURSEBOOK_APPLIED);
}

CTEST_SUITE("pursebook_limit",
            {"r4_silence_spends_no_money", t_r4_silence_spends_no_money},
            {"a_once_purse_gets_only_the_difference_of_a_higher_limit", t_a_once_purse_gets_only_the_difference_of_a_higher_limit},
            {"only_a_whole_word_of_a_person_sets_a_limit", t_only_a_whole_word_of_a_person_sets_a_limit},
            {"the_highest_limit", t_the_highest_limit},
            {"a_lower_limit_closes_until_it_fits_again", t_a_lower_limit_closes_until_it_fits_again},
            {"a_release_opens_a_purse_that_fits_again", t_a_release_opens_a_purse_that_fits_again},
            {"a_lower_limit_or_one_below_what_is_used_ends_no_overrun",
             t_a_lower_limit_or_one_below_what_is_used_ends_no_overrun},
            {"a_purse_is_named_once_and_32_fit", t_a_purse_is_named_once_and_32_fit})
