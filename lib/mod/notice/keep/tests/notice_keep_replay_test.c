#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/notice/keep/tests/notice_keep_bench.h"

enum { START = KEEP_BENCH_T0, REVIEW = KEEP_BENCH_REVIEW, MACHINE = KEEP_BENCH_MACHINE, NEWS = KEEP_BENCH_NEWS,
       DAY = KEEP_BENCH_DAY, PLACES = 16, NEVER = PLACES };

static notice_book whole;

static bool closes(uint64_t number, uint32_t at_s) {
    notice_closed closed = {.number = number, .how = NOTICE_HOW_ANSWERED, .person = 3};
    return keep_bench_step(KEEP_BENCH_CLOSED, &closed, sizeof closed, keep_bench_us(at_s)) == EVTEST_OK;
}

static bool several(uint32_t at_s) {
    notice_keep_sent[0] = keep_bench_says(MACHINE, 7, 30);
    notice_keep_sent[1] = keep_bench_ends(MACHINE, 7, 31);
    notice_keep_sent[2] = keep_bench_says(MACHINE, 7, 32);
    notice_keep_sent[3] = keep_bench_says(NEWS, 7, 33);
    return keep_bench_many(4, at_s);
}

static bool early_scene(uint32_t scene) {
    switch (scene) {
    case 0: return keep_bench_raise(MACHINE, 1, 10, START);
    case 1: return keep_bench_raise(MACHINE, 1, 12, START + 1);
    case 2: return keep_bench_over(MACHINE, 1, 11, START + 2);
    case 3: return keep_bench_over(MACHINE, 1, 13, START + 3);
    case 4: return keep_bench_raise(MACHINE, 1, 12, START + 4);
    case 5: return keep_bench_raise(MACHINE, 1, 14, START + 3 + NOTICE_KEEP_COMES_BACK_S);
    default: return several(START + 700);
    }
}

static bool late_scene(uint32_t scene) {
    switch (scene) {
    case 7: return keep_bench_raise(REVIEW, 1, 15, 0);
    case 8: return closes(2, START + 800);
    case 9: return keep_bench_raise(MACHINE, 7, 32, START + 801);
    case 10: return keep_bench_raise(MACHINE, 7, 40, START + 801 + NOTICE_KEEP_COMES_BACK_S);
    case 11: return keep_bench_raise(KEEP_BENCH_STRANGE, 7, 41, START + DAY);
    case 12: return closes(4, START + DAY);
    case 13: return keep_bench_over(REVIEW, 1, 42, START + DAY + 1);
    case 14: return keep_bench_raise(MACHINE, 9, 43, START + DAY + NOTICE_KEEP_CLOSED_S - 1);
    default: return keep_bench_raise(MACHINE, 9, 44, START + DAY + NOTICE_KEEP_CLOSED_S);
    }
}

static bool tell(uint32_t crash) {
    bool holds = keep_bench_open(true);
    for (uint32_t scene = 0; scene < PLACES; scene++) {
        holds = holds && (scene < 7 ? early_scene(scene) : late_scene(scene));
        if (scene == crash) holds = holds && keep_bench_restart(START) && keep_bench_restart(0);
    }
    return holds;
}

static void t_the_log_gives_the_same_bytes_after_every_step_and_restart(ctest_t *test) {
    CHECK(test, tell(NEVER));
    memcpy(&whole, &keep_bench_state()->book, sizeof whole);
    CHECK_EQ_U64(test, whole.last_number, 6);
    for (uint32_t crash = 0; crash < PLACES; crash++) {
        CHECK(test, tell(crash));
        CHECK(test, memcmp(&whole, &keep_bench_state()->book, sizeof whole) == 0);
    }
}

static void t_another_table_does_not_change_what_was_kept(ctest_t *test) {
    CHECK(test, tell(NEVER));
    keep_bench_change_table();
    CHECK(test, keep_bench_replays());
    CHECK(test, keep_bench_raise(MACHINE, 20, 60, START + 9 * DAY));
    CHECK_EQ_U64(test, keep_bench_refused(), NOTICE_REASON_KIND);
}

static void t_a_new_level_in_the_table_is_a_change(ctest_t *test) {
    CHECK(test, keep_bench_open(true));
    CHECK(test, keep_bench_raise(REVIEW, 1, 10, START));
    keep_bench_change_table();
    CHECK(test, keep_bench_restart(START) == false);
    CHECK(test, keep_bench_raise(REVIEW, 1, 11, START));
    CHECK_EQ_U64(test, keep_bench_row(REVIEW, 1)->kept.level, NOTICE_NEWS);
    CHECK_EQ_U64(test, keep_bench_row(REVIEW, 1)->kept.change, 2);
}

CTEST_SUITE("notice_keep_replay",
            {"the_log_gives_the_same_bytes_after_every_step_and_restart", t_the_log_gives_the_same_bytes_after_every_step_and_restart},
            {"another_table_does_not_change_what_was_kept", t_another_table_does_not_change_what_was_kept},
            {"a_new_level_in_the_table_is_a_change", t_a_new_level_in_the_table_is_a_change})
