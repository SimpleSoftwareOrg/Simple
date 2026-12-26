#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/notice/keep/tests/notice_keep_bench.h"

enum { START = KEEP_BENCH_T0, MACHINE = KEEP_BENCH_MACHINE, ACT = KEEP_BENCH_ACT, SHARE = NOTICE_KEEP_SENDER_SHARE, HALF = 64,
       ROOM = NOTICE_KEEP_IN_ONE_STEP };

static void t_two_causes_of_one_step_get_two_numbers(ctest_t *test) {
    CHECK(test, keep_bench_open(true));
    notice_keep_sent[0] = keep_bench_says(MACHINE, 1, 5);
    notice_keep_sent[1] = keep_bench_says(MACHINE, 2, 5);
    CHECK(test, keep_bench_many(2, START));
    CHECK_EQ_U64(test, keep_bench_open_rows(), 2);
    CHECK_EQ_U64(test, keep_bench_row(MACHINE, 1)->kept.number, 1);
    CHECK_EQ_U64(test, keep_bench_row(MACHINE, 2)->kept.number, 2);
}

static void t_one_cause_raised_twice_in_a_step_is_one_entry(ctest_t *test) {
    CHECK(test, keep_bench_open(true));
    notice_keep_sent[0] = keep_bench_says(MACHINE, 1, 5);
    notice_keep_sent[1] = keep_bench_says(MACHINE, 1, 6);
    notice_keep_sent[2] = keep_bench_says(MACHINE, 1, 9);
    notice_keep_sent[1].raise.holds_up = 3;
    notice_keep_sent[2].raise.holds_up = 3;
    CHECK(test, keep_bench_many(3, START));
    CHECK_EQ_U64(test, keep_bench_count(KEEP_BENCH_KEPT), 2);
    CHECK_EQ_U64(test, keep_bench_rows(), 1);
    CHECK_EQ_U64(test, keep_bench_row(MACHINE, 1)->kept.change, 2);
    CHECK_EQ_U64(test, keep_bench_row(MACHINE, 1)->kept.raise.holds_up, 3);
    CHECK(test, keep_bench_over(MACHINE, 1, 8, START));
    CHECK(test, keep_bench_silent());
    CHECK(test, keep_bench_over(MACHINE, 1, 9, START));
    CHECK(test, !keep_bench_is_open(MACHINE, 1));
}

static void t_raise_over_and_raise_in_one_step_keep_their_order(ctest_t *test) {
    CHECK(test, keep_bench_open(true));
    notice_keep_sent[0] = keep_bench_says(MACHINE, 1, 5);
    notice_keep_sent[1] = keep_bench_ends(MACHINE, 1, 6);
    CHECK(test, keep_bench_many(2, START));
    CHECK(test, !keep_bench_is_open(MACHINE, 1));
    CHECK_EQ_U64(test, keep_bench_count(KEEP_BENCH_CLOSED), 1);
    notice_keep_sent[0] = keep_bench_says(MACHINE, 1, 7);
    notice_keep_sent[1] = keep_bench_ends(MACHINE, 1, 8);
    notice_keep_sent[2] = keep_bench_says(MACHINE, 1, 9);
    notice_keep_sent[3] = keep_bench_ends(MACHINE, 1, 8);
    CHECK(test, keep_bench_many(4, START + 1));
    CHECK_EQ_U64(test, keep_bench_count(KEEP_BENCH_CLOSED), 1);
    CHECK(test, keep_bench_is_open(MACHINE, 1));
    CHECK_EQ_U64(test, keep_bench_row(MACHINE, 1)->kept.change, 3);
}

static void t_the_last_free_place_is_given_once(ctest_t *test) {
    CHECK(test, keep_bench_open(false));
    for (uint32_t done = 0; done < NOTICE_KEEP_PLAIN_MOST - 1; done++) {
        CHECK(test, keep_bench_raise(MACHINE, done, 5, START));
    }
    notice_keep_sent[0] = keep_bench_says(MACHINE, 2000, 5);
    notice_keep_sent[1] = keep_bench_says(MACHINE, 2001, 5);
    notice_keep_sent[2] = keep_bench_says(MACHINE, 2002, 5);
    notice_keep_sent[3] = keep_bench_ends(MACHINE, 7, 6);
    notice_keep_sent[4] = keep_bench_says(MACHINE, 2003, 5);
    CHECK(test, keep_bench_many(5, START));
    CHECK_EQ_U64(test, keep_bench_count(KEEP_BENCH_REFUSED), 2);
    CHECK_EQ_U64(test, keep_bench_count(KEEP_BENCH_KEPT), 3);
    CHECK(test, keep_bench_is_open(MACHINE, 2000));
    CHECK(test, !keep_bench_is_open(MACHINE, 2001));
    CHECK(test, keep_bench_is_open(MACHINE, 2003));
    CHECK(test, keep_bench_is_open(KEEP_BENCH_FULL, 0));
    CHECK_EQ_U64(test, keep_bench_open_rows(), NOTICE_KEEP_PLAIN_MOST + 1);
    CHECK(test, keep_bench_replays());
}

static void send_share(uint32_t first, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) notice_keep_sent[first + index] = keep_bench_says(MACHINE, first + index, 5);
}

static void t_more_requests_in_one_step_than_it_holds_are_refused(ctest_t *test) {
    CHECK(test, keep_bench_open(false));
    send_share(0, HALF);
    for (uint32_t index = HALF; index < SHARE; index++) notice_keep_sent[index] = keep_bench_ends(MACHINE, index - HALF, 6);
    send_share(SHARE, HALF);
    for (uint32_t index = SHARE + HALF; index < 2 * SHARE; index++) notice_keep_sent[index] = keep_bench_ends(MACHINE, index - HALF, 6);
    CHECK(test, keep_bench_many(2 * SHARE, START));
    CHECK_EQ_U64(test, keep_bench_count(KEEP_BENCH_KEPT), ROOM - (SHARE - HALF));
    CHECK_EQ_U64(test, keep_bench_count(KEEP_BENCH_REFUSED), SHARE + HALF - ROOM);
    CHECK_EQ_U64(test, keep_bench_refused(), NOTICE_REASON_FULL);
    CHECK_EQ_U64(test, keep_bench_count(KEEP_BENCH_CLOSED), 2 * (SHARE - HALF));
    CHECK_EQ_U64(test, keep_bench_open_rows(), HALF - (SHARE - HALF));
    CHECK(test, keep_bench_row(KEEP_BENCH_FULL, 0) == NULL);
    CHECK(test, keep_bench_replays());
    CHECK(test, keep_bench_raise(MACHINE, SHARE + HALF - 1, 5, START));
    CHECK(test, keep_bench_is_open(MACHINE, SHARE + HALF - 1));
}

static void t_a_refused_raise_before_a_good_one_does_not_count(ctest_t *test) {
    CHECK(test, keep_bench_open(true));
    notice_keep_sent[0] = keep_bench_says(MACHINE, 1, 5);
    notice_keep_sent[0].title = "bad \xFF";
    notice_keep_sent[1] = keep_bench_says(MACHINE, 1, 6);
    CHECK(test, keep_bench_many(2, START));
    CHECK_EQ_U64(test, keep_bench_refused(), NOTICE_REASON_TEXT);
    CHECK(test, keep_bench_is_open(MACHINE, 1));
    CHECK(test, keep_bench_answered(1, START));
    CHECK(test, keep_bench_raise(MACHINE, 1, 6, START + 1));
    CHECK(test, keep_bench_silent());
    CHECK(test, !keep_bench_is_open(MACHINE, 1));
}

static void t_a_refused_raise_before_an_over_of_another_source_can_come_again(ctest_t *test) {
    CHECK(test, keep_bench_open(true));
    notice_keep_sent[0] = keep_bench_says(MACHINE, 1, 5);
    notice_keep_sent[0].title = "bad \xFF";
    notice_keep_sent[1] = keep_bench_ends(MACHINE, 1, 90);
    notice_keep_sent[1].over.source_system = 2;
    CHECK(test, keep_bench_raise(MACHINE, 1, 4, START));
    CHECK(test, keep_bench_many(2, START));
    CHECK(test, !keep_bench_is_open(MACHINE, 1));
    CHECK(test, keep_bench_raise(MACHINE, 1, 5, START + 1));
    CHECK(test, keep_bench_is_open(MACHINE, 1));
}

static void t_an_over_past_the_room_closes_after_its_first_step_broke(ctest_t *test) {
    notice_keep_say ends = keep_bench_ends(MACHINE, 500, 6);
    CHECK(test, keep_bench_open(false));
    CHECK(test, keep_bench_raise(MACHINE, 500, 5, START));
    CHECK(test, keep_bench_send_broken(&ends, START));
    send_share(0, HALF);
    for (uint32_t index = HALF; index < SHARE; index++) notice_keep_sent[index] = keep_bench_ends(MACHINE, 900, 6);
    send_share(SHARE, SHARE - HALF);
    notice_keep_sent[ROOM] = ends;
    CHECK(test, keep_bench_many(ROOM + 1, START));
    CHECK_EQ_U64(test, keep_bench_count(KEEP_BENCH_REFUSED), 0);
    CHECK(test, !keep_bench_is_open(MACHINE, 500));
    CHECK(test, keep_bench_replays());
}

static void t_overs_past_the_room_close_once(ctest_t *test) {
    CHECK(test, keep_bench_open(false));
    send_share(0, HALF);
    for (uint32_t index = HALF; index < SHARE; index++) notice_keep_sent[index] = keep_bench_ends(MACHINE, 900, 6);
    send_share(SHARE, SHARE - HALF);
    notice_keep_sent[ROOM] = keep_bench_ends(MACHINE, 1, 6);
    notice_keep_sent[ROOM + 1] = keep_bench_ends(MACHINE, 1, 7);
    notice_keep_sent[ROOM + 2] = keep_bench_ends(MACHINE, 2, 6);
    notice_keep_sent[ROOM + 3] = keep_bench_says(MACHINE, 1, 8);
    notice_keep_sent[ROOM + 4] = keep_bench_ends(MACHINE, 1, 9);
    CHECK(test, keep_bench_many(ROOM + 5, START));
    CHECK_EQ_U64(test, keep_bench_count(KEEP_BENCH_CLOSED), 2);
    CHECK(test, !keep_bench_is_open(MACHINE, 1));
    CHECK(test, !keep_bench_is_open(MACHINE, 2));
    CHECK(test, keep_bench_replays());
}

CTEST_SUITE("notice_keep_step", {"two_causes_of_one_step_get_two_numbers", t_two_causes_of_one_step_get_two_numbers},
            {"one_cause_raised_twice_in_a_step_is_one_entry", t_one_cause_raised_twice_in_a_step_is_one_entry},
            {"raise_over_and_raise_in_one_step_keep_their_order", t_raise_over_and_raise_in_one_step_keep_their_order},
            {"the_last_free_place_is_given_once", t_the_last_free_place_is_given_once},
            {"more_requests_in_one_step_than_it_holds_are_refused", t_more_requests_in_one_step_than_it_holds_are_refused},
            {"a_refused_raise_before_a_good_one_does_not_count", t_a_refused_raise_before_a_good_one_does_not_count},
            {"a_refused_raise_before_an_over_of_another_source_can_come_again",
             t_a_refused_raise_before_an_over_of_another_source_can_come_again},
            {"an_over_past_the_room_closes_after_its_first_step_broke", t_an_over_past_the_room_closes_after_its_first_step_broke},
            {"overs_past_the_room_close_once", t_overs_past_the_room_close_once})
