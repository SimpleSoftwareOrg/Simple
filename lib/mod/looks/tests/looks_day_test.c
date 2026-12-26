#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/looks/tests/looks_bench.h"

enum { ANNA = LOOKS_BENCH_ANNA, CARA = LOOKS_BENCH_CARA, MOST = LOOKS_DAY_MOST, FIRST_GUEST = 100, FAR_DAYS = 30000 };

static looks_day before;

static int64_t day_start(int64_t days) {
    return (looks_bench_t0 / looks_bench_day_us + days) * looks_bench_day_us;
}

static uint32_t over_of(uint32_t person) {
    const looks_person *row = looks_person_of(looks_bench_day(), person);
    return row == NULL ? 0u : row->over;
}

static bool same_after_a_start(int64_t time_us) {
    before = *looks_bench_day();
    looks_bench_forget();
    return evtest_kit_start(looks_bench_kit(), 2, time_us) == EVTEST_OK && memcmp(&before, looks_bench_day(), sizeof before) == 0;
}

static void t_the_201st_opening_in_a_day_is_refused(ctest_t *test) {
    CHECK(test, looks_bench_open_with_people());
    CHECK_EQ_U64(test, looks_bench_open_many(ANNA, MOST, looks_bench_t0), 200);
    CHECK_EQ_U64(test, over_of(ANNA), 0);
    CHECK_EQ_U64(test, looks_bench_open_many(ANNA, 1, looks_bench_t0), 0);
    CHECK_EQ_U64(test, over_of(ANNA), 1);
    CHECK_EQ_U64(test, looks_bench_open_many(ANNA, 2, day_start(1) - 1), 0);
    CHECK_EQ_U64(test, over_of(ANNA), 3);
    CHECK_EQ_U64(test, looks_bench_opened(ANNA), 200);
    CHECK_EQ_U64(test, looks_bench_open_many(CARA, MOST + 1, looks_bench_t0), 200);
}

static void t_the_next_day_begins_with_nothing(ctest_t *test) {
    CHECK(test, looks_bench_open_with_people());
    CHECK_EQ_U64(test, looks_bench_open_many(ANNA, MOST + 1, day_start(1) - 1), MOST);
    CHECK_EQ_U64(test, looks_bench_open_many(ANNA, 1, day_start(1)), 1);
    CHECK_EQ_U64(test, looks_bench_opened(ANNA), 1);
    CHECK_EQ_U64(test, over_of(ANNA), 0);
    CHECK_EQ_U64(test, looks_bench_open_many(ANNA, MOST, day_start(1)), MOST - 1);
}

static void t_a_start_and_a_new_day_leave_the_count_as_it_was(ctest_t *test) {
    CHECK(test, looks_bench_open_with_people());
    CHECK_EQ_U64(test, looks_bench_open_many(ANNA, MOST - 1, day_start(1) - 2), MOST - 1);
    CHECK(test, same_after_a_start(day_start(1) - 1));
    CHECK_EQ_U64(test, looks_bench_open_many(ANNA, 2, day_start(1) - 1), 1);
    CHECK(test, same_after_a_start(day_start(1)));
    CHECK_EQ_U64(test, looks_bench_open_many(ANNA, MOST + 1, day_start(1)), MOST);
    CHECK(test, same_after_a_start(day_start(1)));
    CHECK_EQ_U64(test, looks_bench_open_many(ANNA, 1, day_start(1)), 0);
}

static void t_a_day_that_is_full_stays_full_when_the_clock_goes_back(ctest_t *test) {
    CHECK(test, looks_bench_open_with_people());
    CHECK_EQ_U64(test, looks_bench_open_many(ANNA, MOST, day_start(1)), MOST);
    CHECK_EQ_U64(test, looks_bench_open_many(ANNA, 1, day_start(1) - 1), 0);
    CHECK_EQ_U64(test, looks_bench_open_many(ANNA, 1, day_start(1)), 0);
    CHECK_EQ_U64(test, looks_bench_open_many(ANNA, 1, day_start(0)), 0);
    CHECK_EQ_U64(test, looks_bench_open_many(ANNA, 1, day_start(1)), 0);
}

static void t_openings_after_a_step_back_count_on_the_later_day(ctest_t *test) {
    CHECK(test, looks_bench_open_with_people());
    CHECK_EQ_U64(test, looks_bench_open_many(ANNA, MOST, day_start(1) - 1), MOST);
    CHECK_EQ_U64(test, looks_bench_open_many(ANNA, 1, day_start(1)), 1);
    CHECK_EQ_U64(test, looks_bench_open_many(ANNA, MOST, day_start(1) - 1), MOST - 1);
    CHECK(test, same_after_a_start(day_start(1) - 1));
    CHECK_EQ_U64(test, looks_bench_open_many(ANNA, 1, day_start(1) - 1), 0);
    CHECK_EQ_U64(test, looks_bench_open_many(ANNA, 1, day_start(1)), 0);
    CHECK_EQ_U64(test, looks_bench_opened(ANNA), MOST);
}

static void t_a_clock_that_was_far_ahead_locks_nobody_out(ctest_t *test) {
    CHECK(test, looks_bench_open_with_people());
    CHECK_EQ_U64(test, looks_bench_open_many(ANNA, MOST - 1, day_start(FAR_DAYS)), MOST - 1);
    CHECK_EQ_U64(test, looks_bench_open_many(ANNA, 2, looks_bench_t0), 1);
    CHECK_EQ_U64(test, over_of(ANNA), 1);
    CHECK_EQ_U64(test, looks_bench_open_many(ANNA, 1, day_start(1)), 1);
    CHECK_EQ_U64(test, looks_bench_opened(ANNA), 1);
}

static void t_a_whole_day_used_far_ahead_ends_tomorrow(ctest_t *test) {
    CHECK(test, looks_bench_open_with_people());
    CHECK_EQ_U64(test, looks_bench_open_many(ANNA, MOST, day_start(FAR_DAYS)), MOST);
    CHECK_EQ_U64(test, looks_bench_open_many(ANNA, 1, looks_bench_t0), 0);
    CHECK_EQ_U64(test, looks_bench_open_many(ANNA, 1, day_start(1)), 1);
    CHECK_EQ_U64(test, looks_bench_open_many(ANNA, MOST + 1, day_start(FAR_DAYS)), MOST);
}

static void t_a_refusal_for_another_reason_is_not_named(ctest_t *test) {
    CHECK(test, looks_bench_open_with_people());
    CHECK_EQ_U64(test, looks_bench_open_many(ANNA, MOST - 1, looks_bench_t0), MOST - 1);
    CHECK(test, looks_bench_remove(ANNA));
    CHECK_EQ_U64(test, looks_bench_open_many(ANNA, 1, looks_bench_t0), 0);
    CHECK_EQ_U64(test, over_of(ANNA), 0);
    CHECK_EQ_U64(test, looks_bench_open_many(LOOKS_BENCH_BEN, 1, looks_bench_t0), 0);
    CHECK(test, looks_person_of(looks_bench_day(), LOOKS_BENCH_BEN) == NULL);
}

static uint32_t opened_by_crowd(void) {
    uint32_t opened = 0;
    looks_noted noted;
    for (uint32_t index = 0; looks_bench_noted(index, &noted); index++) opened += noted.answer == LOOKS_OPENED ? 1u : 0u;
    return opened;
}

static void t_questions_of_one_step_do_not_pass_the_200_together(ctest_t *test) {
    CHECK(test, looks_bench_open_with_people());
    CHECK(test, looks_bench_crowd_asks(ANNA, 3, looks_bench_t0));
    CHECK_EQ_U64(test, opened_by_crowd(), 3);
    CHECK_EQ_U64(test, looks_bench_open_many(ANNA, MOST - 4, looks_bench_t0), MOST - 4);
    CHECK(test, looks_bench_crowd_asks(ANNA, 3, looks_bench_t0));
    CHECK_EQ_U64(test, opened_by_crowd(), 1);
    CHECK_EQ_U64(test, looks_bench_opened(ANNA), MOST);
    CHECK_EQ_U64(test, looks_bench_day()->waiting, 0);
}

static void t_a_step_that_was_refused_leaves_nothing_waiting(ctest_t *test) {
    looks_asked asked = looks_bench_question(ANNA, 0);
    evtest_event event = {.kind = LOOKS_BENCH_ASKED, .len = sizeof asked, .payload = &asked, .time_us = looks_bench_t0, .stored = true};
    CHECK(test, looks_bench_open_with_people());
    CHECK_EQ_I64(test, looks_bench_step(&event), EVTEST_REFUSED);
    CHECK_EQ_U64(test, looks_bench_day()->waiting, 0);
    CHECK_EQ_U64(test, looks_bench_open_many(ANNA, MOST, looks_bench_t0), MOST);
}

static bool folds_opened(uint32_t person, int64_t time_us) {
    looks_noted noted = {.asked = 1, .event = 1, .person = person, .system = 2, .why = LOOKS_FIND, .answer = LOOKS_OPENED};
    evtest_event event = {.kind = LOOKS_BENCH_NOTED, .len = sizeof noted, .payload = &noted, .time_us = time_us, .stored = true};
    return evtest_kit_fold(looks_bench_kit(), &event) == EVTEST_OK;
}

static void t_a_note_without_a_time_or_a_person_changes_nothing(ctest_t *test) {
    CHECK(test, looks_bench_open_with_people());
    CHECK_EQ_U64(test, looks_bench_open_many(ANNA, 2, looks_bench_t0), 2);
    before = *looks_bench_day();
    CHECK(test, folds_opened(ANNA, INT64_MIN) && folds_opened(ANNA, -1) && folds_opened(0, looks_bench_t0));
    CHECK(test, memcmp(&before, looks_bench_day(), sizeof before) == 0);
    CHECK(test, folds_opened(ANNA, looks_bench_t0));
    CHECK_EQ_U64(test, looks_bench_opened(ANNA), 3);
}

static void t_an_old_place_is_taken_only_when_none_is_empty(ctest_t *test) {
    CHECK(test, looks_bench_open_with_people());
    CHECK_EQ_U64(test, looks_bench_open_many(ANNA, MOST, looks_bench_t0), MOST);
    CHECK_EQ_U64(test, looks_bench_open_many(CARA, 1, day_start(2)), 1);
    CHECK_EQ_U64(test, looks_bench_opened(ANNA), MOST);
    CHECK_EQ_U64(test, looks_bench_open_many(ANNA, 1, looks_bench_t0), 0);
}

static bool fill_with_guests(void) {
    bool holds = looks_bench_open();
    for (uint32_t index = 0; index < LOOKS_PEOPLE_MOST; index++) {
        holds = holds && looks_bench_add(FIRST_GUEST + index, true) &&
                looks_bench_open_many(FIRST_GUEST + index, 1, looks_bench_t0) == 1u;
    }
    return holds && looks_bench_remove(FIRST_GUEST) && looks_bench_add(ANNA, true);
}

static void t_a_full_list_refuses_and_gives_its_old_places_away(ctest_t *test) {
    CHECK(test, fill_with_guests());
    CHECK_EQ_U64(test, looks_bench_open_many(ANNA, 1, looks_bench_t0), 0);
    CHECK_EQ_U64(test, looks_bench_open_many(ANNA, 1, day_start(1)), 0);
    CHECK_EQ_U64(test, looks_bench_open_many(FIRST_GUEST + 1, 1, looks_bench_t0), 1);
    CHECK_EQ_U64(test, looks_bench_opened(FIRST_GUEST + 1), 2);
    CHECK_EQ_U64(test, looks_bench_open_many(ANNA, MOST + 1, day_start(2)), MOST);
    CHECK(test, looks_person_of(looks_bench_day(), FIRST_GUEST) == NULL);
}

static void t_the_last_place_goes_to_one_question_of_a_step(ctest_t *test) {
    CHECK(test, fill_with_guests());
    CHECK_EQ_U64(test, looks_bench_open_many(FIRST_GUEST + 1, 1, day_start(1)), 1);
    for (uint32_t index = 2; index < LOOKS_PEOPLE_MOST; index++) {
        CHECK_EQ_U64(test, looks_bench_open_many(FIRST_GUEST + index, 1, day_start(1)), 1);
    }
    CHECK(test, looks_bench_crowd_asks(ANNA, 2, day_start(2)));
    CHECK_EQ_U64(test, opened_by_crowd(), 1);
    CHECK_EQ_U64(test, looks_bench_opened(ANNA), 1);
}

CTEST_SUITE("looks_day", {"the_201st_opening_in_a_day_is_refused", t_the_201st_opening_in_a_day_is_refused},
            {"the_next_day_begins_with_nothing", t_the_next_day_begins_with_nothing},
            {"a_start_and_a_new_day_leave_the_count_as_it_was", t_a_start_and_a_new_day_leave_the_count_as_it_was},
            {"a_day_that_is_full_stays_full_when_the_clock_goes_back", t_a_day_that_is_full_stays_full_when_the_clock_goes_back},
            {"openings_after_a_step_back_count_on_the_later_day", t_openings_after_a_step_back_count_on_the_later_day},
            {"a_clock_that_was_far_ahead_locks_nobody_out", t_a_clock_that_was_far_ahead_locks_nobody_out},
            {"a_whole_day_used_far_ahead_ends_tomorrow", t_a_whole_day_used_far_ahead_ends_tomorrow},
            {"a_refusal_for_another_reason_is_not_named", t_a_refusal_for_another_reason_is_not_named},
            {"questions_of_one_step_do_not_pass_the_200_together", t_questions_of_one_step_do_not_pass_the_200_together},
            {"a_step_that_was_refused_leaves_nothing_waiting", t_a_step_that_was_refused_leaves_nothing_waiting},
            {"a_note_without_a_time_or_a_person_changes_nothing", t_a_note_without_a_time_or_a_person_changes_nothing},
            {"an_old_place_is_taken_only_when_none_is_empty", t_an_old_place_is_taken_only_when_none_is_empty},
            {"a_full_list_refuses_and_gives_its_old_places_away", t_a_full_list_refuses_and_gives_its_old_places_away},
            {"the_last_place_goes_to_one_question_of_a_step", t_the_last_place_goes_to_one_question_of_a_step})
