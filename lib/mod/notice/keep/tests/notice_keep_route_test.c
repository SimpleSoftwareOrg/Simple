#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/notice/keep/tests/notice_keep_bench.h"

enum { START = KEEP_BENCH_T0, MACHINE = KEEP_BENCH_MACHINE, OWN = 20, FAR = 1000000, ROOM = NOTICE_KEEP_IN_ONE_STEP,
       BURST = ROOM + 72, BEHIND = 2 * ROOM + 40, IDLE = BEHIND + 4 };

static bool own_steps(bool replay_each) {
    bool holds = keep_bench_open(replay_each);
    for (uint32_t thing = 100; thing < 100 + OWN; thing++) holds = holds && keep_bench_raise(MACHINE, thing, 1, START);
    return holds;
}

static bool routed_raise(uint32_t thing, uint64_t source, uint64_t number, uint32_t at_s) {
    keep_bench_from(number);
    return keep_bench_raise(MACHINE, thing, source, at_s);
}

static bool routed_over(uint32_t thing, uint64_t source, uint64_t number, uint32_t at_s) {
    keep_bench_from(number);
    return keep_bench_over(MACHINE, thing, source, at_s);
}

static void t_many_routed_raises_are_all_kept(ctest_t *test) {
    CHECK(test, own_steps(false));
    for (uint32_t index = 1; index <= BURST; index++) {
        CHECK(test, routed_raise(FAR + index, index, index, START + index));
        CHECK_EQ_U64(test, keep_bench_count(KEEP_BENCH_REFUSED), 0);
    }
    CHECK_EQ_U64(test, keep_bench_open_rows(), OWN + BURST);
    CHECK(test, keep_bench_replays());
}

static void t_routed_requests_are_decided_on_the_list_of_now(ctest_t *test) {
    CHECK(test, own_steps(true));
    CHECK(test, routed_raise(7, 1, 1, START));
    CHECK(test, routed_over(7, 2, 2, START + 1));
    CHECK(test, keep_bench_restart(START + 2));
    CHECK(test, routed_raise(7, 3, 3, START + 5000));
    CHECK_EQ_U64(test, keep_bench_row(MACHINE, 7)->kept.number, OWN + 2);
    CHECK_EQ_U64(test, keep_bench_row(MACHINE, 7)->kept.change, 1);
    CHECK(test, routed_over(7, 4, 4, START + 5001));
    CHECK(test, !keep_bench_is_open(MACHINE, 7));
}

static uint32_t first_refused(uint32_t step_s) {
    for (uint32_t index = 0; index < BURST; index++) {
        if (!routed_raise(100, 1000 + index, keep_bench_next() - ROOM - 1, START + index * step_s)) return 0;
        if (keep_bench_refused() != 0) return index;
    }
    return BURST;
}

static bool idle_steps(void) {
    bool holds = own_steps(false);
    for (uint32_t index = 0; index < IDLE; index++) holds = holds && keep_bench_many(0, START);
    return holds;
}

static void t_routed_raises_that_change_nothing_do_not_fill_the_room(ctest_t *test) {
    CHECK(test, idle_steps());
    CHECK_EQ_U64(test, first_refused(1), BURST);
    CHECK(test, keep_bench_replays());
    CHECK(test, own_steps(false));
    for (uint32_t index = 0; index < ROOM + 2; index++) CHECK(test, keep_bench_raise(MACHINE, 100, 2 + index, START));
    CHECK_EQ_U64(test, first_refused(0), BURST);
    CHECK(test, keep_bench_replays());
}

static void t_the_room_can_only_fill_in_one_microsecond(ctest_t *test) {
    CHECK(test, idle_steps());
    CHECK_EQ_U64(test, first_refused(0), ROOM);
    CHECK_EQ_U64(test, keep_bench_refused(), NOTICE_REASON_FULL);
    CHECK(test, routed_raise(7, 1, keep_bench_next() - ROOM - 1, START + 1));
    CHECK(test, keep_bench_is_open(MACHINE, 7));
    CHECK_EQ_U64(test, first_refused(1), BURST);
    CHECK(test, keep_bench_replays());
}

static void t_what_has_its_result_does_not_fill_the_room(ctest_t *test) {
    CHECK(test, idle_steps());
    for (uint32_t index = 0; index < BURST; index++) {
        CHECK(test, routed_raise(FAR + index, 1, keep_bench_next() - BEHIND, START));
        CHECK_EQ_U64(test, keep_bench_count(KEEP_BENCH_KEPT), 1);
    }
    CHECK(test, idle_steps());
    for (uint32_t index = 0; index < BURST; index++) {
        keep_bench_from(keep_bench_next() - BEHIND);
        CHECK(test, keep_bench_raise(KEEP_BENCH_STRANGE, index, 1, START));
        CHECK_EQ_U64(test, keep_bench_refused(), NOTICE_REASON_KIND);
    }
}

static void t_a_routed_raise_whose_step_broke_is_not_decided_again(ctest_t *test) {
    notice_keep_say broken = keep_bench_says(MACHINE, 7, 1);
    CHECK(test, own_steps(true));
    CHECK(test, keep_bench_many(0, START) && keep_bench_many(0, START) && keep_bench_many(0, START));
    keep_bench_from(keep_bench_next() - 2);
    CHECK(test, keep_bench_send_broken(&broken, START));
    CHECK(test, routed_raise(8, 1, keep_bench_next() - 3, START));
    CHECK_EQ_U64(test, keep_bench_row(MACHINE, 8)->kept.number, OWN + 1);
    CHECK(test, routed_raise(7, 1, keep_bench_next() - 3, START));
    CHECK_EQ_U64(test, keep_bench_row(MACHINE, 7)->kept.number, OWN + 2);
}

static void t_a_great_source_number_does_not_hide_the_next_step(ctest_t *test) {
    CHECK(test, keep_bench_open(true));
    CHECK(test, routed_raise(1, 5, FAR, START));
    keep_bench_from(0);
    notice_keep_sent[0] = keep_bench_says(MACHINE, 2, 5);
    notice_keep_sent[1] = keep_bench_says(MACHINE, 3, 5);
    CHECK(test, keep_bench_many(2, START));
    CHECK_EQ_U64(test, keep_bench_row(MACHINE, 2)->kept.number, 2);
    CHECK_EQ_U64(test, keep_bench_row(MACHINE, 3)->kept.number, 3);
}

static bool equal_step(uint32_t *first) {
    bool holds = own_steps(false);
    for (uint32_t index = 0; index < 4; index++) notice_keep_sent[index] = keep_bench_says(MACHINE, 100 + index, 2);
    holds = holds && keep_bench_many(4, START) && keep_bench_count(KEEP_BENCH_KEPT) == 0;
    *first = (keep_bench_next() - 4) & UINT32_MAX;
    return holds;
}

static void t_a_routed_raise_that_looks_like_one_of_the_step_is_right(ctest_t *test) {
    uint32_t first = 0;
    for (uint32_t place = 0; place < 7; place++) {
        CHECK(test, equal_step(&first));
        CHECK(test, routed_raise(100, 3, first - 2 + place, START));
        CHECK(test, keep_bench_silent());
        CHECK(test, routed_over(101, 3, first - 1 + place, START));
        CHECK(test, !keep_bench_is_open(MACHINE, 101));
        CHECK(test, routed_raise(101, 4, first + place, START));
        CHECK_EQ_U64(test, keep_bench_row(MACHINE, 101)->kept.change, 2);
        CHECK(test, routed_raise(7, 1, first + 1 + place, START));
        CHECK_EQ_U64(test, keep_bench_row(MACHINE, 7)->kept.number, OWN + 1);
        CHECK(test, keep_bench_replays());
    }
}

CTEST_SUITE("notice_keep_route", {"many_routed_raises_are_all_kept", t_many_routed_raises_are_all_kept},
            {"routed_requests_are_decided_on_the_list_of_now", t_routed_requests_are_decided_on_the_list_of_now},
            {"routed_raises_that_change_nothing_do_not_fill_the_room", t_routed_raises_that_change_nothing_do_not_fill_the_room},
            {"the_room_can_only_fill_in_one_microsecond", t_the_room_can_only_fill_in_one_microsecond},
            {"what_has_its_result_does_not_fill_the_room", t_what_has_its_result_does_not_fill_the_room},
            {"a_routed_raise_whose_step_broke_is_not_decided_again", t_a_routed_raise_whose_step_broke_is_not_decided_again},
            {"a_great_source_number_does_not_hide_the_next_step", t_a_great_source_number_does_not_hide_the_next_step},
            {"a_routed_raise_that_looks_like_one_of_the_step_is_right", t_a_routed_raise_that_looks_like_one_of_the_step_is_right})
