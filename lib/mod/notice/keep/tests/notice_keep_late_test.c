#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/notice/keep/tests/notice_keep_bench.h"

enum { START = KEEP_BENCH_T0, REVIEW = KEEP_BENCH_REVIEW, MACHINE = KEEP_BENCH_MACHINE };

static void t_what_is_over_closes_its_entry(ctest_t *test) {
    notice_keep_say ends = keep_bench_ends(MACHINE, 3, 9);
    notice_closed closed;
    ends.over.person = 4;
    ends.over.how = NOTICE_HOW_SILENCE;
    CHECK(test, keep_bench_open(true));
    CHECK(test, keep_bench_raise(MACHINE, 3, 5, START));
    CHECK(test, keep_bench_raise(MACHINE, 4, 6, START));
    CHECK(test, keep_bench_send(&ends, START + 1));
    CHECK(test, keep_bench_heard(KEEP_BENCH_CLOSED, 0, &closed, sizeof closed));
    CHECK_EQ_U64(test, evtest_output_count(&keep_bench_kit()->bench), 1);
    CHECK_EQ_U64(test, closed.number, 1);
    CHECK_EQ_U64(test, closed.source, 9);
    CHECK_EQ_U64(test, closed.source_system, 1);
    CHECK_EQ_U64(test, closed.person, 4);
    CHECK_EQ_U64(test, closed.how, NOTICE_HOW_SILENCE);
    CHECK_EQ_U64(test, keep_bench_row(MACHINE, 3)->closed_s, START + 1);
    CHECK_EQ_U64(test, keep_bench_row(MACHINE, 3)->by_person, 4);
    CHECK(test, keep_bench_is_open(MACHINE, 4));
}

static void t_over_for_an_unknown_cause_does_nothing(ctest_t *test) {
    CHECK(test, keep_bench_open(true));
    CHECK(test, keep_bench_over(MACHINE, 3, 9, START));
    CHECK(test, keep_bench_silent());
    CHECK(test, keep_bench_raise(MACHINE, 3, 10, START));
    CHECK(test, keep_bench_over(REVIEW, 3, 11, START));
    CHECK(test, keep_bench_silent());
    CHECK(test, keep_bench_over(MACHINE, 4, 11, START));
    CHECK(test, keep_bench_silent());
    CHECK_EQ_U64(test, keep_bench_open_rows(), 1);
}

static void t_a_late_over_does_not_close_the_new_trouble(ctest_t *test) {
    CHECK(test, keep_bench_open(true));
    CHECK(test, keep_bench_raise(MACHINE, 3, 5, START));
    CHECK(test, keep_bench_over(MACHINE, 3, 7, START));
    CHECK(test, keep_bench_raise(MACHINE, 3, 9, START));
    CHECK(test, keep_bench_over(MACHINE, 3, 8, START));
    CHECK(test, keep_bench_silent());
    CHECK(test, keep_bench_is_open(MACHINE, 3));
    CHECK(test, keep_bench_over(MACHINE, 3, 9, START));
    CHECK(test, !keep_bench_is_open(MACHINE, 3));
}

static void t_an_equal_raise_counts_for_the_order(ctest_t *test) {
    CHECK(test, keep_bench_open(true));
    CHECK(test, keep_bench_raise(MACHINE, 3, 5, START));
    CHECK(test, keep_bench_raise(MACHINE, 3, 9, START));
    CHECK(test, keep_bench_silent());
    CHECK(test, keep_bench_over(MACHINE, 3, 8, START));
    CHECK(test, keep_bench_silent());
    CHECK(test, keep_bench_is_open(MACHINE, 3));
}

static void t_only_numbers_of_one_source_are_compared(ctest_t *test) {
    notice_keep_say raise = keep_bench_says(MACHINE, 3, 2);
    notice_keep_say ends = keep_bench_ends(MACHINE, 3, 90);
    raise.raise.source_system = 16;
    raise.words = "Another place says so too.";
    CHECK(test, keep_bench_open(true));
    CHECK(test, keep_bench_raise(MACHINE, 3, 100, START));
    CHECK(test, keep_bench_send(&raise, START));
    CHECK_EQ_U64(test, keep_bench_count(KEEP_BENCH_KEPT), 1);
    CHECK(test, keep_bench_send(&ends, START));
    CHECK(test, keep_bench_silent());
    ends.over.source_system = 16;
    ends.over.source = 1;
    CHECK(test, keep_bench_send(&ends, START));
    CHECK(test, keep_bench_silent());
    ends.over.source = 3;
    CHECK(test, keep_bench_send(&ends, START));
    CHECK_EQ_U64(test, keep_bench_count(KEEP_BENCH_CLOSED), 1);
}

static bool was_over(void) {
    return keep_bench_open(true) && keep_bench_raise(MACHINE, 3, 5, START) && keep_bench_over(MACHINE, 3, 7, START) &&
           !keep_bench_is_open(MACHINE, 3);
}

static void t_a_second_over_does_not_close_what_came_after_the_first(ctest_t *test) {
    notice_keep_say raise = keep_bench_says(MACHINE, 3, 2);
    raise.raise.source_system = 2;
    CHECK(test, was_over());
    CHECK(test, keep_bench_over(MACHINE, 3, 7, START));
    CHECK(test, keep_bench_silent());
    CHECK(test, keep_bench_send(&raise, START));
    CHECK(test, keep_bench_is_open(MACHINE, 3));
    CHECK(test, keep_bench_over(MACHINE, 3, 7, START));
    CHECK(test, keep_bench_silent());
    CHECK(test, keep_bench_is_open(MACHINE, 3));
}

static void t_a_late_raise_does_not_open_what_is_over(ctest_t *test) {
    CHECK(test, keep_bench_open(true));
    CHECK(test, keep_bench_raise(MACHINE, 3, 5, START));
    CHECK(test, keep_bench_over(MACHINE, 3, 7, START));
    CHECK(test, keep_bench_raise(MACHINE, 3, 6, START));
    CHECK(test, keep_bench_silent());
    CHECK(test, keep_bench_raise(MACHINE, 3, 6, START + 4 * KEEP_BENCH_DAY));
    CHECK(test, keep_bench_silent());
    CHECK(test, keep_bench_raise(MACHINE, 3, 7, START + 5));
    CHECK(test, keep_bench_is_open(MACHINE, 3));
}

static void t_an_older_raise_does_not_bring_back_older_words(ctest_t *test) {
    notice_keep_say older = keep_bench_says(MACHINE, 3, 5);
    older.words = "It is slow.";
    CHECK(test, keep_bench_open(true));
    CHECK(test, keep_bench_raise(MACHINE, 3, 6, START));
    CHECK(test, keep_bench_send(&older, START));
    CHECK(test, keep_bench_silent());
}

static void t_a_raise_that_comes_twice_does_not_open_an_answered_entry(ctest_t *test) {
    notice_closed closed = {.number = 1, .person = 3, .how = NOTICE_HOW_ANSWERED};
    CHECK(test, keep_bench_open(true));
    CHECK(test, keep_bench_raise(REVIEW, 3, 4, START));
    CHECK(test, keep_bench_raise(REVIEW, 3, 5, START));
    CHECK_EQ_I64(test, keep_bench_step(KEEP_BENCH_CLOSED, &closed, sizeof closed, keep_bench_us(START)), EVTEST_OK);
    CHECK(test, keep_bench_raise(REVIEW, 3, 5, START));
    CHECK(test, keep_bench_silent());
    CHECK(test, keep_bench_raise(REVIEW, 3, 5, START + 4 * KEEP_BENCH_DAY));
    CHECK(test, keep_bench_silent());
    CHECK(test, keep_bench_raise(REVIEW, 3, 6, START));
    CHECK(test, keep_bench_is_open(REVIEW, 3));
}

static void t_over_after_an_answer_still_stops_a_late_raise(ctest_t *test) {
    notice_closed closed = {.number = 1, .person = 3, .how = NOTICE_HOW_ANSWERED};
    CHECK(test, keep_bench_open(true));
    CHECK(test, keep_bench_raise(REVIEW, 3, 5, START));
    CHECK_EQ_I64(test, keep_bench_step(KEEP_BENCH_CLOSED, &closed, sizeof closed, keep_bench_us(START)), EVTEST_OK);
    CHECK(test, keep_bench_over(REVIEW, 3, 8, START));
    CHECK(test, keep_bench_silent());
    CHECK(test, keep_bench_raise(REVIEW, 3, 6, START));
    CHECK(test, keep_bench_silent());
    CHECK_EQ_U64(test, keep_bench_row(REVIEW, 3)->how, NOTICE_HOW_ANSWERED);
}

static void t_an_over_whose_step_broke_can_come_again(ctest_t *test) {
    notice_keep_say ends = keep_bench_ends(MACHINE, 3, 7);
    CHECK(test, keep_bench_open(true));
    CHECK(test, keep_bench_raise(MACHINE, 3, 5, START));
    CHECK(test, keep_bench_send_broken(&ends, START));
    CHECK(test, keep_bench_is_open(MACHINE, 3));
    CHECK(test, keep_bench_over(MACHINE, 3, 7, START));
    CHECK(test, !keep_bench_is_open(MACHINE, 3));
}

static void t_a_raise_whose_step_broke_can_come_again(ctest_t *test) {
    notice_keep_say again = keep_bench_says(MACHINE, 3, 9);
    CHECK(test, was_over());
    CHECK(test, keep_bench_send_broken(&again, START));
    CHECK(test, !keep_bench_is_open(MACHINE, 3));
    CHECK(test, keep_bench_raise(MACHINE, 3, 9, START));
    CHECK(test, keep_bench_is_open(MACHINE, 3));
}

static notice_keep_say bad_text(uint32_t thing, uint64_t source, uint8_t system) {
    notice_keep_say say = keep_bench_says(MACHINE, thing, source);
    say.raise.source_system = system;
    say.title = "bad \xFF";
    return say;
}

static bool stays_closed(uint32_t thing, uint64_t source) {
    return keep_bench_raise(MACHINE, thing, source, START) && keep_bench_silent() && !keep_bench_is_open(MACHINE, thing);
}

static void t_a_second_try_that_breaks_does_not_open_an_answered_entry(ctest_t *test) {
    notice_keep_say again = keep_bench_says(MACHINE, 3, 6);
    notice_keep_say bad = bad_text(3, 6, 1);
    CHECK(test, keep_bench_open(true));
    CHECK(test, keep_bench_raise(MACHINE, 3, 6, START));
    CHECK(test, keep_bench_send_broken(&again, START));
    CHECK(test, keep_bench_answered(1, START));
    CHECK(test, stays_closed(3, 6));
    CHECK(test, keep_bench_send(&bad, START));
    CHECK_EQ_U64(test, keep_bench_refused(), NOTICE_REASON_TEXT);
    CHECK(test, stays_closed(3, 6));
}

static void t_a_refused_raise_counts_for_its_own_source_only(ctest_t *test) {
    notice_keep_say bad = bad_text(3, 2, 2);
    notice_keep_say good = keep_bench_says(MACHINE, 3, 2);
    good.raise.source_system = 2;
    CHECK(test, keep_bench_open(true));
    CHECK(test, keep_bench_raise(MACHINE, 3, 6, START));
    CHECK(test, keep_bench_answered(1, START));
    CHECK(test, keep_bench_send(&bad, START));
    CHECK(test, stays_closed(3, 6));
    CHECK(test, keep_bench_raise(MACHINE, 3, 7, START));
    CHECK(test, keep_bench_answered(1, START));
    CHECK(test, keep_bench_send(&good, START));
    CHECK(test, keep_bench_is_open(MACHINE, 3));
}

static void t_a_refusal_of_another_system_is_not_about_the_last_raise(ctest_t *test) {
    ev_step_refused refused = {.at_seq = 1, .reason = EV_REFUSED_OVER_BUDGET, .kind = KEEP_BENCH_RAISE};
    evtest_event refusal = {.kind = EV_KIND_STEP_REFUSED, .len = sizeof refused, .payload = &refused, .time_us = keep_bench_us(START)};
    CHECK(test, keep_bench_open(true));
    CHECK(test, keep_bench_raise(MACHINE, 3, 5, START));
    CHECK(test, keep_bench_raise(MACHINE, 3, 6, START));
    CHECK(test, keep_bench_silent());
    CHECK_EQ_I64(test, evtest_kit_fold(keep_bench_kit(), &refusal), EVTEST_OK);
    CHECK(test, keep_bench_answered(1, START));
    CHECK(test, keep_bench_raise(MACHINE, 3, 6, START));
    CHECK(test, keep_bench_silent());
}

static bool many_other_causes(void) {
    bool holds = true;
    for (uint32_t thing = 100; thing < 100 + NOTICE_BOOK_ROWS + 76; thing++) {
        holds = holds && keep_bench_raise(MACHINE, thing, 1, START) && keep_bench_over(MACHINE, thing, 2, START);
    }
    return holds;
}

static void t_a_late_over_is_known_after_many_other_causes(ctest_t *test) {
    CHECK(test, keep_bench_open(false));
    CHECK(test, keep_bench_raise(MACHINE, 1, 5, START));
    CHECK(test, keep_bench_raise(MACHINE, 1, 9, START));
    CHECK(test, many_other_causes());
    CHECK(test, keep_bench_over(MACHINE, 1, 8, START));
    CHECK(test, keep_bench_is_open(MACHINE, 1));
    CHECK(test, keep_bench_replays());
    CHECK(test, keep_bench_over(MACHINE, 1, 9, START));
    CHECK(test, !keep_bench_is_open(MACHINE, 1));
}

CTEST_SUITE("notice_keep_late", {"what_is_over_closes_its_entry", t_what_is_over_closes_its_entry},
            {"over_for_an_unknown_cause_does_nothing", t_over_for_an_unknown_cause_does_nothing},
            {"a_late_over_does_not_close_the_new_trouble", t_a_late_over_does_not_close_the_new_trouble},
            {"an_equal_raise_counts_for_the_order", t_an_equal_raise_counts_for_the_order},
            {"only_numbers_of_one_source_are_compared", t_only_numbers_of_one_source_are_compared},
            {"a_second_over_does_not_close_what_came_after_the_first", t_a_second_over_does_not_close_what_came_after_the_first},
            {"a_late_raise_does_not_open_what_is_over", t_a_late_raise_does_not_open_what_is_over},
            {"an_older_raise_does_not_bring_back_older_words", t_an_older_raise_does_not_bring_back_older_words},
            {"a_raise_that_comes_twice_does_not_open_an_answered_entry", t_a_raise_that_comes_twice_does_not_open_an_answered_entry},
            {"over_after_an_answer_still_stops_a_late_raise", t_over_after_an_answer_still_stops_a_late_raise},
            {"an_over_whose_step_broke_can_come_again", t_an_over_whose_step_broke_can_come_again},
            {"a_raise_whose_step_broke_can_come_again", t_a_raise_whose_step_broke_can_come_again},
            {"a_second_try_that_breaks_does_not_open_an_answered_entry", t_a_second_try_that_breaks_does_not_open_an_answered_entry},
            {"a_refused_raise_counts_for_its_own_source_only", t_a_refused_raise_counts_for_its_own_source_only},
            {"a_refusal_of_another_system_is_not_about_the_last_raise", t_a_refusal_of_another_system_is_not_about_the_last_raise},
            {"a_late_over_is_known_after_many_other_causes", t_a_late_over_is_known_after_many_other_causes})
