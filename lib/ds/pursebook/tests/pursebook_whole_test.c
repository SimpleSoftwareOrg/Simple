#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/pursebook/pursebook.h"
#include "lib/ds/pursebook/tests/pursebook_kit.h"

static void sums(ctest_t *test, uint64_t purse, uint64_t used, uint64_t reserved) {
    CHECK_EQ_U64(test, pursebook_kit_look(purse).used, used);
    CHECK_EQ_U64(test, pursebook_kit_look(purse).reserved, reserved);
}

static void changes_nothing(ctest_t *test, pursebook_rc answer) {
    CHECK_EQ_U64(test, answer, PURSEBOOK_REPEATED);
    CHECK(test, pursebook_kit_unchanged());
}

static void t_the_whole_run_replaces_its_answers(ctest_t *test) {
    for (uint64_t place = 0; place <= 2; place++) {
        CHECK(test, pursebook_kit_family(5000, KIT_LIMIT) != NULL);
        (void)pursebook_kit_reserve(KIT_RUN, KIT_KEY, 600);
        (void)pursebook_kit_reserve(KIT_RUN + 1, KIT_KEY, 100);
        (void)pursebook_kit_use(KIT_RUN + 1, 1, 40);
        for (uint64_t number = 1; number <= place; number++) (void)pursebook_kit_use(KIT_RUN, number, 100);
        CHECK_EQ_U64(test, pursebook_kit_whole(KIT_RUN, 250), PURSEBOOK_APPLIED);
        pursebook_kit_remember();
        for (uint64_t number = 1; number <= 3; number++) changes_nothing(test, pursebook_kit_use(KIT_RUN, number, 100));
        changes_nothing(test, pursebook_kit_use_at(KIT_RUN, 200, 100, KIT_JANUARY));
        changes_nothing(test, pursebook_kit_whole(KIT_RUN, 900));
        sums(test, KIT_KEY, 290, 410);
        sums(test, KIT_ABOVE, 290, 410);
    }
}

static void t_a_whole_run_of_0_costs_nothing(ctest_t *test) {
    CHECK(test, pursebook_kit_open(PURSEBOOK_ONCE) != NULL);
    (void)pursebook_kit_reserve(KIT_RUN, KIT_KEY, 600);
    (void)pursebook_kit_use(KIT_RUN, 1, 600);
    CHECK_EQ_U64(test, pursebook_kit_whole(KIT_RUN, 0), PURSEBOOK_APPLIED);
    sums(test, KIT_KEY, 0, 600);
}

static void t_a_whole_run_above_the_reservation_closes_the_purse(ctest_t *test) {
    CHECK(test, pursebook_kit_open(PURSEBOOK_MONTH) != NULL);
    (void)pursebook_kit_reserve(KIT_RUN, KIT_KEY, 100);
    (void)pursebook_kit_reserve(KIT_RUN + 1, KIT_KEY, 100);
    (void)pursebook_kit_use(KIT_RUN, 1, 60);
    CHECK_EQ_U64(test, pursebook_kit_whole(KIT_RUN, 100), PURSEBOOK_APPLIED);
    CHECK_EQ_U64(test, pursebook_kit_whole(KIT_RUN + 1, 101), PURSEBOOK_APPLIED_AND_CLOSED);
    CHECK_EQ_U64(test, pursebook_kit_look(KIT_KEY).state, PURSEBOOK_ABOVE_RESERVATION);
    sums(test, KIT_KEY, 201, 0);
}

static void t_a_lower_whole_run_neither_ends_nor_repeats_an_overrun(ctest_t *test) {
    CHECK(test, pursebook_kit_open(PURSEBOOK_MONTH) != NULL);
    (void)pursebook_kit_reserve(KIT_RUN, KIT_KEY, 100);
    (void)pursebook_kit_reserve(KIT_RUN + 1, KIT_KEY, 100);
    (void)pursebook_kit_use(KIT_RUN, 1, 150);
    (void)pursebook_kit_use(KIT_RUN + 1, 1, 150);
    CHECK_EQ_U64(test, pursebook_kit_whole(KIT_RUN, 90), PURSEBOOK_APPLIED);
    CHECK_EQ_U64(test, pursebook_kit_look(KIT_KEY).state, PURSEBOOK_ABOVE_RESERVATION);
    (void)pursebook_kit_say(KIT_KEY, KIT_LIMIT, PURSEBOOK_MONTH, KIT_NOW);
    CHECK_EQ_U64(test, pursebook_kit_whole(KIT_RUN + 1, 140), PURSEBOOK_APPLIED);
    CHECK_EQ_U64(test, pursebook_kit_look(KIT_KEY).state, PURSEBOOK_OPEN);
    sums(test, KIT_KEY, 230, 10);
}

static void t_a_sum_that_falls_opens_the_purse_again(ctest_t *test) {
    CHECK(test, pursebook_kit_family(KIT_LIMIT, KIT_LIMIT) != NULL);
    (void)pursebook_kit_reserve(KIT_RUN, KIT_KEY, 700);
    (void)pursebook_kit_use(KIT_RUN, 1, 700);
    (void)pursebook_kit_end(KIT_RUN);
    (void)pursebook_kit_say(KIT_KEY, 500, PURSEBOOK_MONTH, KIT_NOW);
    (void)pursebook_kit_say(KIT_ABOVE, 600, PURSEBOOK_MONTH, KIT_NOW);
    CHECK_EQ_U64(test, pursebook_kit_look(KIT_ABOVE).state, PURSEBOOK_ABOVE_LIMIT);
    CHECK_EQ_U64(test, pursebook_kit_look(KIT_KEY).state, PURSEBOOK_ABOVE_LIMIT);
    CHECK_EQ_U64(test, pursebook_kit_look(KIT_OTHER).state, PURSEBOOK_PARENT_CLOSED);
    CHECK_EQ_U64(test, pursebook_kit_whole(KIT_RUN, 450), PURSEBOOK_APPLIED);
    CHECK_EQ_U64(test, pursebook_kit_look(KIT_ABOVE).state, PURSEBOOK_OPEN);
    CHECK_EQ_U64(test, pursebook_kit_look(KIT_KEY).state, PURSEBOOK_OPEN);
    CHECK_EQ_U64(test, pursebook_kit_look(KIT_OTHER).state, PURSEBOOK_OPEN);
    CHECK_EQ_U64(test, pursebook_kit_look(KIT_KEY).room, 50);
    CHECK_EQ_U64(test, pursebook_kit_reserve(KIT_RUN + 1, KIT_OTHER, 150), PURSEBOOK_APPLIED);
}

static void over_the_month(ctest_t *test, uint64_t whole, uint64_t january) {
    CHECK(test, pursebook_kit_open(PURSEBOOK_MONTH) != NULL);
    (void)pursebook_kit_reserve(KIT_RUN, KIT_KEY, 600);
    (void)pursebook_kit_use(KIT_RUN, 1, 50);
    (void)pursebook_kit_use_at(KIT_RUN, 2, 30, KIT_JANUARY);
    (void)pursebook_kit_whole_at(KIT_RUN, whole, KIT_JANUARY);
    sums(test, KIT_KEY, january, 600 - whole);
    pursebook_kit_remember();
    changes_nothing(test, pursebook_kit_use_at(KIT_RUN, 3, 20, KIT_JANUARY));
}

static void t_a_run_over_the_end_of_the_month_is_counted_once(ctest_t *test) {
    over_the_month(test, 100, 50);
    over_the_month(test, 60, 10);
    over_the_month(test, 50, 0);
    over_the_month(test, 20, 0);
}

static void t_a_whole_run_stays_in_its_month(ctest_t *test) {
    CHECK(test, pursebook_kit_open(PURSEBOOK_MONTH) != NULL);
    (void)pursebook_kit_reserve(KIT_RUN, KIT_KEY, 600);
    (void)pursebook_kit_whole(KIT_RUN, 100);
    (void)pursebook_kit_reserve_at(KIT_RUN + 1, KIT_KEY, 1, KIT_JANUARY);
    sums(test, KIT_KEY, 0, 501);
}

static void once_above_a_month(ctest_t *test, uint64_t whole, uint64_t january) {
    pursebook *book = pursebook_kit_begin();
    (void)pursebook_name(book, KIT_ABOVE, 0);
    (void)pursebook_name(book, KIT_KEY, KIT_ABOVE);
    (void)pursebook_kit_say(KIT_ABOVE, KIT_LIMIT, PURSEBOOK_ONCE, KIT_NOW);
    (void)pursebook_kit_say(KIT_KEY, KIT_LIMIT, PURSEBOOK_MONTH, KIT_NOW);
    (void)pursebook_kit_reserve(KIT_RUN, KIT_KEY, 600);
    (void)pursebook_kit_use(KIT_RUN, 1, 50);
    (void)pursebook_kit_use_at(KIT_RUN, 2, 30, KIT_JANUARY);
    sums(test, KIT_ABOVE, 80, 520);
    (void)pursebook_kit_whole_at(KIT_RUN, whole, KIT_JANUARY);
    sums(test, KIT_ABOVE, whole, 600 - whole);
    sums(test, KIT_KEY, january, 600 - whole);
}

static void t_a_once_purse_counts_the_whole_run_of_two_months(ctest_t *test) {
    once_above_a_month(test, 100, 50);
    once_above_a_month(test, 60, 10);
    once_above_a_month(test, 20, 0);
}

static void t_a_purse_that_becomes_once_counts_from_its_month(ctest_t *test) {
    CHECK(test, pursebook_kit_open(PURSEBOOK_MONTH) != NULL);
    (void)pursebook_kit_reserve(KIT_RUN, KIT_KEY, 600);
    (void)pursebook_kit_use(KIT_RUN, 1, 50);
    (void)pursebook_kit_use_at(KIT_RUN, 2, 30, KIT_JANUARY);
    (void)pursebook_kit_say(KIT_KEY, KIT_LIMIT, PURSEBOOK_ONCE, KIT_JANUARY);
    (void)pursebook_kit_whole_at(KIT_RUN, 60, KIT_JANUARY);
    sums(test, KIT_KEY, 10, 540);
}

static void t_a_job_without_a_figure_counts_as_reserved(ctest_t *test) {
    CHECK(test, pursebook_kit_family(5000, KIT_LIMIT) != NULL);
    (void)pursebook_kit_reserve(KIT_RUN, KIT_KEY, 600);
    (void)pursebook_kit_end_job_at(KIT_RUN, KIT_NOW);
    sums(test, KIT_KEY, 600, 0);
    sums(test, KIT_ABOVE, 600, 0);
    CHECK_EQ_U64(test, pursebook_kit_whole(KIT_RUN, 500), PURSEBOOK_APPLIED);
    sums(test, KIT_KEY, 500, 0);
    sums(test, KIT_ABOVE, 500, 0);
    (void)pursebook_kit_reserve(KIT_RUN + 1, KIT_KEY, 300);
    (void)pursebook_kit_end_job_at(KIT_RUN + 1, KIT_NOW);
    CHECK_EQ_U64(test, pursebook_kit_use(KIT_RUN + 1, 2, 10), PURSEBOOK_APPLIED);
    CHECK_EQ_U64(test, pursebook_kit_use(KIT_RUN + 1, 1, 0), PURSEBOOK_APPLIED);
    sums(test, KIT_KEY, 510, 0);
    sums(test, KIT_ABOVE, 510, 0);
}

static void t_a_job_with_a_figure_or_no_job_gives_the_rest_back(ctest_t *test) {
    CHECK(test, pursebook_kit_open(PURSEBOOK_MONTH) != NULL);
    for (uint64_t run = 1; run <= 3; run++) (void)pursebook_kit_reserve(run, KIT_KEY, 300);
    (void)pursebook_kit_use(1, 1, 0);
    (void)pursebook_kit_whole(2, 7);
    (void)pursebook_kit_end_job_at(1, KIT_NOW);
    (void)pursebook_kit_end_job_at(2, KIT_NOW);
    (void)pursebook_kit_end(3);
    sums(test, KIT_KEY, 7, 0);
}

static void t_a_job_without_a_figure_counts_in_the_month_of_its_end(ctest_t *test) {
    CHECK(test, pursebook_kit_open(PURSEBOOK_MONTH) != NULL);
    (void)pursebook_kit_reserve(KIT_RUN, KIT_KEY, 600);
    (void)pursebook_kit_reserve(KIT_RUN + 1, KIT_KEY, 100);
    (void)pursebook_kit_reserve(KIT_RUN + 2, KIT_KEY, 100);
    (void)pursebook_kit_end_job_at(KIT_RUN + 1, KIT_NOW);
    (void)pursebook_kit_end_job_at(KIT_RUN + 2, KIT_NOW);
    (void)pursebook_kit_end_job_at(KIT_RUN, KIT_JANUARY);
    sums(test, KIT_KEY, 600, 0);
    (void)pursebook_kit_whole_at(KIT_RUN + 1, 30, KIT_JANUARY);
    (void)pursebook_kit_use_at(KIT_RUN + 2, 1, 5, KIT_JANUARY);
    sums(test, KIT_KEY, 605, 0);
}

static void end_without_a_figure(ctest_t *test, pursebook_period above) {
    CHECK(test, pursebook_kit_family(5000, KIT_LIMIT) != NULL);
    (void)pursebook_kit_say(KIT_ABOVE, 5000, above, KIT_NOW);
    (void)pursebook_kit_reserve(KIT_RUN, KIT_KEY, 600);
    (void)pursebook_kit_end_job_at(KIT_RUN, KIT_NOW);
}

static void t_a_job_without_a_figure_is_counted_once_over_the_month(ctest_t *test) {
    static const uint64_t wholes[] = {0, 500, 600, 601};
    for (uint64_t place = 0; place < 8; place++) {
        uint64_t whole = wholes[place / 2];
        end_without_a_figure(test, PURSEBOOK_MONTH);
        if (place % 2 == 1) {
            CHECK_EQ_U64(test, pursebook_kit_use_at(KIT_RUN, 1, 5, KIT_JANUARY), PURSEBOOK_APPLIED);
            sums(test, KIT_KEY, 5, 0);
            sums(test, KIT_ABOVE, 5, 0);
        }
        CHECK_EQ_U64(test, pursebook_kit_whole_at(KIT_RUN, whole, KIT_JANUARY),
                     whole > 600 ? PURSEBOOK_APPLIED_AND_CLOSED : PURSEBOOK_APPLIED);
        sums(test, KIT_KEY, whole > 600 ? 1 : 0, 0);
        sums(test, KIT_ABOVE, whole > 600 ? 1 : 0, 0);
    }
}

static void t_what_was_reserved_counts_only_where_it_stayed(ctest_t *test) {
    end_without_a_figure(test, PURSEBOOK_ONCE);
    (void)pursebook_kit_use_at(KIT_RUN, 1, 5, KIT_JANUARY);
    sums(test, KIT_ABOVE, 5, 0);
    (void)pursebook_kit_whole_at(KIT_RUN, 610, KIT_JANUARY + UINT64_C(40) * KIT_DAY_S);
    sums(test, KIT_ABOVE, 610, 0);
    sums(test, KIT_KEY, 5, 0);
    end_without_a_figure(test, PURSEBOOK_MONTH);
    (void)pursebook_kit_use(KIT_RUN, 1, 5);
    (void)pursebook_kit_whole_at(KIT_RUN, 500, KIT_JANUARY);
    sums(test, KIT_KEY, 495, 0);
}

static void t_what_is_reserved_again_never_begins_at_zero(ctest_t *test) {
    static const uint64_t months[] = {KIT_NOW, KIT_JANUARY, KIT_JANUARY + UINT64_C(40) * KIT_DAY_S};
    CHECK(test, pursebook_kit_open(PURSEBOOK_MONTH) != NULL);
    (void)pursebook_kit_say(KIT_KEY, INT64_MAX, PURSEBOOK_MONTH, KIT_NOW);
    for (uint64_t turn = 0; turn < 3; turn++) {
        CHECK_EQ_U64(test, pursebook_kit_reserve_at(turn + 1, KIT_KEY, INT64_MAX, months[turn]), PURSEBOOK_APPLIED);
        (void)pursebook_kit_use_at(turn + 1, 1, INT64_MAX, months[turn]);
    }
    for (uint64_t run = 1; run <= 3; run++) (void)pursebook_kit_whole_at(run, 0, months[2]);
    sums(test, KIT_KEY, 0, UINT64_MAX);
    CHECK_EQ_U64(test, pursebook_kit_look(KIT_KEY).state, PURSEBOOK_ABOVE_LIMIT);
}

static void t_a_sum_too_large_to_count_stays_until_the_next_month(ctest_t *test) {
    CHECK(test, pursebook_kit_open(PURSEBOOK_MONTH) != NULL);
    (void)pursebook_kit_reserve(KIT_RUN, KIT_KEY, 100);
    (void)pursebook_kit_reserve(KIT_RUN + 1, KIT_KEY, 100);
    (void)pursebook_kit_use(KIT_RUN, 1, UINT64_MAX);
    (void)pursebook_kit_use(KIT_RUN + 1, 1, 50);
    (void)pursebook_kit_whole(KIT_RUN, 10);
    CHECK_EQ_U64(test, pursebook_kit_look(KIT_KEY).used, UINT64_MAX);
    (void)pursebook_kit_use_at(KIT_RUN + 1, 2, 5, KIT_JANUARY);
    CHECK_EQ_U64(test, pursebook_kit_look(KIT_KEY).used, 5);
}

CTEST_SUITE("pursebook_whole",
            {"the_whole_run_replaces_its_answers", t_the_whole_run_replaces_its_answers},
            {"a_whole_run_of_0_costs_nothing", t_a_whole_run_of_0_costs_nothing},
            {"a_whole_run_above_the_reservation_closes_the_purse", t_a_whole_run_above_the_reservation_closes_the_purse},
            {"a_lower_whole_run_neither_ends_nor_repeats_an_overrun", t_a_lower_whole_run_neither_ends_nor_repeats_an_overrun},
            {"a_sum_that_falls_opens_the_purse_again", t_a_sum_that_falls_opens_the_purse_again},
            {"a_run_over_the_end_of_the_month_is_counted_once", t_a_run_over_the_end_of_the_month_is_counted_once},
            {"a_whole_run_stays_in_its_month", t_a_whole_run_stays_in_its_month},
            {"a_once_purse_counts_the_whole_run_of_two_months", t_a_once_purse_counts_the_whole_run_of_two_months},
            {"a_purse_that_becomes_once_counts_from_its_month", t_a_purse_that_becomes_once_counts_from_its_month},
            {"a_job_without_a_figure_counts_as_reserved", t_a_job_without_a_figure_counts_as_reserved},
            {"a_job_with_a_figure_or_no_job_gives_the_rest_back", t_a_job_with_a_figure_or_no_job_gives_the_rest_back},
            {"a_job_without_a_figure_counts_in_the_month_of_its_end",
             t_a_job_without_a_figure_counts_in_the_month_of_its_end},
            {"a_job_without_a_figure_is_counted_once_over_the_month",
             t_a_job_without_a_figure_is_counted_once_over_the_month},
            {"what_was_reserved_counts_only_where_it_stayed", t_what_was_reserved_counts_only_where_it_stayed},
            {"what_is_reserved_again_never_begins_at_zero", t_what_is_reserved_again_never_begins_at_zero},
            {"a_sum_too_large_to_count_stays_until_the_next_month", t_a_sum_too_large_to_count_stays_until_the_next_month})
