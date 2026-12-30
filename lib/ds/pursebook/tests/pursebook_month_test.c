#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/pursebook/pursebook.h"
#include "lib/ds/pursebook/tests/pursebook_kit.h"

enum { TURNS = 6, DAY_2027_03_01 = 20878, DAY_2028_03_01 = 21244, DAY_2099_12_31 = 47481 };

static uint64_t midnight(uint32_t day) {
    return UINT64_C(1) * day * KIT_DAY_S;
}

static void fill(uint64_t time_s) {
    pursebook *book = pursebook_kit_begin();
    (void)pursebook_name(book, KIT_KEY, 0);
    (void)pursebook_kit_say(KIT_KEY, KIT_LIMIT, PURSEBOOK_MONTH, time_s);
    (void)pursebook_kit_reserve_at(KIT_RUN, KIT_KEY, KIT_LIMIT, time_s);
    (void)pursebook_kit_use_at(KIT_RUN, 1, KIT_LIMIT, time_s);
}

static void turns_at(ctest_t *test, uint64_t turn) {
    fill(turn - 1u);
    CHECK_EQ_U64(test, pursebook_kit_reserve_at(KIT_RUN + 1, KIT_KEY, 1, turn - 1u), PURSEBOOK_NO_ROOM);
    CHECK_EQ_U64(test, pursebook_kit_reserve_at(KIT_RUN + 1, KIT_KEY, KIT_LIMIT, turn), PURSEBOOK_APPLIED);
    CHECK_EQ_U64(test, pursebook_kit_use_at(KIT_RUN + 1, 1, KIT_LIMIT, turn), PURSEBOOK_APPLIED);
    CHECK_EQ_U64(test, pursebook_kit_reserve_at(KIT_RUN + 2, KIT_KEY, 1, turn + 1u), PURSEBOOK_NO_ROOM);
}

static void t_the_month_turns_at_midnight_utc(ctest_t *test) {
    static const uint32_t firsts[TURNS] = {KIT_NEW_YEAR, 20850, DAY_2027_03_01, DAY_2028_03_01, 20635, 20666};
    for (uint32_t index = 0; index < TURNS; index++) turns_at(test, midnight(firsts[index]));
}

static void t_no_other_midnight_turns_the_month(ctest_t *test) {
    fill(midnight(KIT_NEW_YEAR));
    for (uint32_t day = 1; day < 31; day++) {
        CHECK_EQ_U64(test, pursebook_kit_reserve_at(KIT_RUN + 1, KIT_KEY, 1, midnight(KIT_NEW_YEAR + day)), PURSEBOOK_NO_ROOM);
    }
    fill(midnight(DAY_2028_03_01 - 2));
    CHECK_EQ_U64(test, pursebook_kit_reserve_at(KIT_RUN + 1, KIT_KEY, 1, midnight(DAY_2028_03_01 - 1)), PURSEBOOK_NO_ROOM);
}

static void t_a_look_sees_the_new_month_and_changes_nothing(ctest_t *test) {
    pursebook *book = pursebook_kit_open(PURSEBOOK_MONTH);
    (void)pursebook_kit_reserve(KIT_RUN, KIT_KEY, 600);
    (void)pursebook_kit_use(KIT_RUN, 1, 200);
    pursebook_kit_remember();
    CHECK_EQ_U64(test, pursebook_look(book, KIT_KEY, midnight(KIT_NEW_YEAR) - 1u).room, 400);
    CHECK_EQ_U64(test, pursebook_look(book, KIT_KEY, midnight(KIT_NEW_YEAR)).room, 600);
    CHECK_EQ_U64(test, pursebook_look(book, KIT_KEY, midnight(KIT_NEW_YEAR)).used, 0);
    CHECK(test, pursebook_kit_unchanged());
}

static void t_a_reservation_goes_along_into_the_new_month(ctest_t *test) {
    pursebook *book = pursebook_kit_open(PURSEBOOK_MONTH);
    pursebook_view view;
    (void)pursebook_kit_reserve(KIT_RUN, KIT_KEY, 600);
    (void)pursebook_kit_use(KIT_RUN, 1, 200);
    CHECK_EQ_U64(test, pursebook_kit_use_at(KIT_RUN, 2, 100, midnight(KIT_NEW_YEAR)), PURSEBOOK_APPLIED);
    view = pursebook_look(book, KIT_KEY, midnight(KIT_NEW_YEAR));
    CHECK_EQ_U64(test, view.used, 100);
    CHECK_EQ_U64(test, view.reserved, 300);
    CHECK_EQ_U64(test, view.room, 600);
}

static void t_a_new_month_does_not_open_after_a_use_above_its_reservation(ctest_t *test) {
    pursebook *book = pursebook_kit_open(PURSEBOOK_MONTH);
    (void)pursebook_kit_reserve(KIT_RUN, KIT_KEY, 600);
    (void)pursebook_kit_use(KIT_RUN, 1, 601);
    CHECK_EQ_U64(test, pursebook_kit_reserve_at(KIT_RUN + 1, KIT_KEY, 1, midnight(KIT_NEW_YEAR)), PURSEBOOK_CLOSED);
    CHECK_EQ_U64(test, pursebook_look(book, KIT_KEY, midnight(DAY_2028_03_01)).state, PURSEBOOK_ABOVE_RESERVATION);
}

static void t_an_older_time_counts_in_the_month_that_runs(ctest_t *test) {
    pursebook *book = pursebook_kit_open(PURSEBOOK_MONTH);
    (void)pursebook_kit_reserve(KIT_RUN, KIT_KEY, 600);
    (void)pursebook_kit_use_at(KIT_RUN, 1, 10, midnight(KIT_NEW_YEAR));
    (void)pursebook_kit_use_at(KIT_RUN, 2, 20, KIT_NOW);
    (void)pursebook_kit_use_at(KIT_RUN, 3, 40, midnight(KIT_NEW_YEAR) + 1u);
    CHECK_EQ_U64(test, pursebook_look(book, KIT_KEY, KIT_NOW).used, 70);
}

static void t_a_reservation_alone_begins_the_new_month(ctest_t *test) {
    CHECK(test, pursebook_kit_open(PURSEBOOK_MONTH) != NULL);
    (void)pursebook_kit_reserve(KIT_RUN, KIT_KEY, 600);
    (void)pursebook_kit_use(KIT_RUN, 1, 600);
    CHECK_EQ_U64(test, pursebook_kit_reserve_at(KIT_RUN + 1, KIT_KEY, KIT_LIMIT, midnight(KIT_NEW_YEAR)), PURSEBOOK_APPLIED);
    CHECK_EQ_U64(test, pursebook_kit_look(KIT_KEY).used, 0);
    CHECK_EQ_U64(test, pursebook_kit_look(KIT_KEY).state, PURSEBOOK_OPEN);
}

static void t_a_new_month_does_not_fill_a_once_purse(ctest_t *test) {
    pursebook *book = pursebook_kit_open(PURSEBOOK_ONCE);
    (void)pursebook_kit_reserve(KIT_RUN, KIT_KEY, KIT_LIMIT);
    (void)pursebook_kit_use(KIT_RUN, 1, 600);
    (void)pursebook_kit_use_at(KIT_RUN, 2, 400, midnight(KIT_NEW_YEAR));
    CHECK_EQ_U64(test, pursebook_look(book, KIT_KEY, midnight(DAY_2027_03_01)).used, KIT_LIMIT);
    CHECK_EQ_U64(test, pursebook_kit_reserve_at(KIT_RUN + 1, KIT_KEY, 1, midnight(DAY_2027_03_01)), PURSEBOOK_NO_ROOM);
}

static void t_a_time_no_clock_has_turns_no_month(ctest_t *test) {
    pursebook *book = pursebook_kit_open(PURSEBOOK_MONTH);
    (void)pursebook_kit_reserve(KIT_RUN, KIT_KEY, 600);
    (void)pursebook_kit_use(KIT_RUN, 1, 10);
    (void)pursebook_kit_use_at(KIT_RUN, 2, 20, UINT64_C(1000) * KIT_NOW);
    (void)pursebook_kit_use_at(KIT_RUN, 3, 40, UINT64_MAX);
    (void)pursebook_kit_use_at(KIT_RUN, 4, 80, 0);
    (void)pursebook_kit_use_at(KIT_RUN, 5, 160, midnight(UINT16_MAX + 1 + KIT_NEW_YEAR));
    CHECK_EQ_U64(test, pursebook_kit_look(KIT_KEY).used, 310);
    CHECK_EQ_U64(test, pursebook_look(book, KIT_KEY, midnight(DAY_2099_12_31 + 1)).used, 310);
    CHECK_EQ_U64(test, pursebook_look(book, KIT_KEY, midnight(DAY_2099_12_31)).used, 0);
}

static void t_a_word_counts_from_the_month_it_was_said_in(ctest_t *test) {
    pursebook *book = pursebook_kit_open(PURSEBOOK_MONTH);
    (void)pursebook_kit_reserve(KIT_RUN, KIT_KEY, 600);
    (void)pursebook_kit_use(KIT_RUN, 1, 600);
    (void)pursebook_kit_say(KIT_KEY, KIT_LIMIT, PURSEBOOK_ONCE, midnight(KIT_NEW_YEAR));
    CHECK_EQ_U64(test, pursebook_look(book, KIT_KEY, midnight(KIT_NEW_YEAR)).used, 0);
    CHECK(test, pursebook_kit_open(PURSEBOOK_ONCE) != NULL);
    (void)pursebook_kit_reserve(KIT_RUN, KIT_KEY, 600);
    (void)pursebook_kit_use(KIT_RUN, 1, 600);
    (void)pursebook_kit_say(KIT_KEY, KIT_LIMIT, PURSEBOOK_MONTH, midnight(KIT_NEW_YEAR));
    CHECK_EQ_U64(test, pursebook_look(book, KIT_KEY, midnight(KIT_NEW_YEAR)).used, 600);
    CHECK_EQ_U64(test, pursebook_look(book, KIT_KEY, midnight(DAY_2027_03_01)).used, 0);
}

CTEST_SUITE("pursebook_month",
            {"the_month_turns_at_midnight_utc", t_the_month_turns_at_midnight_utc},
            {"no_other_midnight_turns_the_month", t_no_other_midnight_turns_the_month},
            {"a_look_sees_the_new_month_and_changes_nothing", t_a_look_sees_the_new_month_and_changes_nothing},
            {"a_reservation_goes_along_into_the_new_month", t_a_reservation_goes_along_into_the_new_month},
            {"a_new_month_does_not_open_after_a_use_above_its_reservation",
             t_a_new_month_does_not_open_after_a_use_above_its_reservation},
            {"an_older_time_counts_in_the_month_that_runs", t_an_older_time_counts_in_the_month_that_runs},
            {"a_reservation_alone_begins_the_new_month", t_a_reservation_alone_begins_the_new_month},
            {"a_new_month_does_not_fill_a_once_purse", t_a_new_month_does_not_fill_a_once_purse},
            {"a_time_no_clock_has_turns_no_month", t_a_time_no_clock_has_turns_no_month},
            {"a_word_counts_from_the_month_it_was_said_in", t_a_word_counts_from_the_month_it_was_said_in})
