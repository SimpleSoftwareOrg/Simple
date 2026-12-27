#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/notice/keep/tests/notice_keep_bench.h"

enum { START = KEEP_BENCH_T0, MACHINE = KEEP_BENCH_MACHINE, ACT = KEEP_BENCH_ACT, NEWS = KEEP_BENCH_NEWS, FULL = KEEP_BENCH_FULL,
       PLAIN = NOTICE_KEEP_PLAIN_MOST, URGENT = NOTICE_KEEP_URGENT_MOST, BATCH = 64, FREED = 16 };

static bool fill(uint16_t kind, uint32_t first, uint32_t count) {
    for (uint32_t done = 0; done < count; done += BATCH) {
        uint32_t left = count - done < BATCH ? count - done : BATCH;
        for (uint32_t index = 0; index < left; index++) {
            notice_keep_sent[index] = keep_bench_says(kind, first + done + index, first + done + index + 1);
        }
        if (!keep_bench_many(left, START) || keep_bench_count(KEEP_BENCH_REFUSED) != 0) return false;
    }
    return true;
}

static bool all_open(uint16_t kind, uint32_t count) {
    for (uint32_t thing = 0; thing < count; thing++) {
        if (!keep_bench_is_open(kind, thing)) return false;
    }
    return true;
}

static bool refused_as_full(uint16_t kind, uint32_t thing, uint32_t entries_said) {
    return keep_bench_raise(kind, thing, 5000 + thing, START + 30 * KEEP_BENCH_DAY) && keep_bench_refused() == NOTICE_REASON_FULL &&
           keep_bench_count(KEEP_BENCH_REFUSED) == 1 && keep_bench_count(KEEP_BENCH_KEPT) == entries_said &&
           !keep_bench_is_open(kind, thing) && keep_bench_is_open(FULL, 0);
}

static bool full_of_machines(void) {
    return keep_bench_open(false) && fill(MACHINE, 0, PLAIN) && keep_bench_open_rows() == 1008 && keep_bench_row(FULL, 0) == NULL;
}

static void t_a_full_list_never_drops_what_waits_for_a_person(ctest_t *test) {
    CHECK(test, full_of_machines());
    CHECK(test, refused_as_full(MACHINE, PLAIN, 1));
    CHECK(test, refused_as_full(NEWS, PLAIN, 0));
    CHECK(test, fill(ACT, 0, URGENT - PLAIN));
    CHECK_EQ_U64(test, keep_bench_open_rows(), 1024);
    CHECK(test, refused_as_full(ACT, 1024, 0));
    CHECK(test, refused_as_full(ACT, 1025, 0));
    CHECK(test, all_open(MACHINE, PLAIN) && all_open(ACT, URGENT - PLAIN));
    CHECK_EQ_U64(test, keep_bench_open_rows(), 1024);
    CHECK(test, keep_bench_replays());
}

static void t_the_last_place_is_for_the_entry_of_the_full_list(ctest_t *test) {
    notice_kept kept;
    notice_texts texts;
    CHECK(test, keep_bench_open(false));
    CHECK(test, fill(ACT, 0, URGENT));
    CHECK_EQ_U64(test, keep_bench_open_rows(), 1023);
    CHECK(test, refused_as_full(ACT, URGENT, 1));
    CHECK(test, keep_bench_heard(KEEP_BENCH_KEPT, 0, &kept, sizeof kept));
    CHECK_EQ_U64(test, kept.raise.kind, FULL);
    CHECK_EQ_U64(test, kept.level, NOTICE_FOR_YOU);
    CHECK_EQ_U64(test, kept.step, NOTICE_STEP_LEAD);
    CHECK_EQ_U64(test, kept.raise.source_system, 1);
    CHECK_EQ_U64(test, kept.number, 1024);
    CHECK(test, notice_book_texts(&keep_bench_state()->book, 1023, &texts));
    CHECK(test, texts.title.len > 0 && texts.words.len > 0);
    CHECK_EQ_U64(test, keep_bench_open_rows(), 1024);
    CHECK(test, refused_as_full(ACT, URGENT + 1, 0));
    CHECK(test, all_open(ACT, URGENT));
}

static void t_a_change_needs_no_new_place(ctest_t *test) {
    notice_keep_say say = keep_bench_says(ACT, 5, 9000);
    say.raise.holds_up = 7;
    CHECK(test, keep_bench_open(false));
    CHECK(test, fill(ACT, 0, URGENT));
    CHECK(test, keep_bench_send(&say, START));
    CHECK_EQ_U64(test, keep_bench_count(KEEP_BENCH_KEPT), 1);
    CHECK_EQ_U64(test, keep_bench_row(ACT, 5)->kept.change, 2);
}

static uint32_t sent_with(uint16_t kind, uint8_t facts, bool asks) {
    notice_keep_say say = keep_bench_says(kind, 7000, 9000);
    say.raise.facts = facts;
    if (asks) {
        say.raise.choices = 1;
        say.choices = "good\n";
    }
    if (!keep_bench_send(&say, START)) return UINT32_MAX;
    return keep_bench_refused();
}

static void t_sixteen_places_wait_for_answers_and_for_what_may_sound(ctest_t *test) {
    CHECK(test, full_of_machines());
    CHECK_EQ_U64(test, sent_with(MACHINE, NOTICE_FACT_USERS_HURT, false), NOTICE_REASON_FULL);
    CHECK_EQ_U64(test, sent_with(MACHINE, NOTICE_FACT_STANDS_STILL, false), 0);
    CHECK_EQ_U64(test, sent_with(NEWS, 0, false), NOTICE_REASON_FULL);
    CHECK_EQ_U64(test, sent_with(NEWS, 0, true), 0);
    CHECK_EQ_U64(test, sent_with(KEEP_BENCH_REVIEW, 0, false), 0);
    CHECK_EQ_U64(test, sent_with(ACT, 0, false), 0);
    CHECK_EQ_U64(test, keep_bench_open_rows(), PLAIN + 5);
}

static bool end_from(uint32_t first, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) notice_keep_sent[index] = keep_bench_ends(MACHINE, first + index, 9000);
    return keep_bench_many(count, START + 9);
}

static bool almost_room(void) {
    return full_of_machines() && keep_bench_raise(MACHINE, PLAIN, 9000, START) && end_from(0, FREED - 1) &&
           keep_bench_count(KEEP_BENCH_CLOSED) == FREED - 1 && keep_bench_is_open(FULL, 0);
}

static void t_the_entry_of_the_full_list_leaves_when_there_is_room(ctest_t *test) {
    notice_closed closed;
    CHECK(test, almost_room());
    CHECK(test, end_from(FREED, 1));
    CHECK_EQ_U64(test, keep_bench_count(KEEP_BENCH_CLOSED), 2);
    CHECK(test, keep_bench_heard(KEEP_BENCH_CLOSED, 1, &closed, sizeof closed));
    CHECK_EQ_U64(test, closed.number, PLAIN + 1);
    CHECK_EQ_U64(test, closed.how, NOTICE_HOW_OVER);
    CHECK_EQ_U64(test, closed.source, 0);
    CHECK(test, !keep_bench_is_open(FULL, 0));
    CHECK(test, keep_bench_replays());
}

static void t_nobody_else_ends_the_entry_of_the_full_list(ctest_t *test) {
    CHECK(test, almost_room());
    CHECK(test, keep_bench_over(FULL, 0, 9000, START + 9));
    CHECK(test, keep_bench_silent());
    CHECK(test, end_from(FREED, 1));
    CHECK(test, end_from(FREED + 1, 1));
    CHECK_EQ_U64(test, keep_bench_count(KEEP_BENCH_CLOSED), 1);
}

static void t_what_was_refused_for_room_can_come_again(ctest_t *test) {
    CHECK(test, almost_room());
    CHECK(test, keep_bench_raise(MACHINE, PLAIN, 9000, START));
    CHECK(test, keep_bench_is_open(MACHINE, PLAIN));
}

static void t_what_comes_back_needs_room_too(ctest_t *test) {
    CHECK(test, keep_bench_open(false));
    CHECK(test, fill(MACHINE, 0, PLAIN));
    CHECK(test, end_from(0, 1));
    CHECK(test, keep_bench_raise(MACHINE, PLAIN, 9000, START + 9));
    CHECK(test, keep_bench_is_open(MACHINE, PLAIN));
    CHECK(test, keep_bench_raise(MACHINE, 0, 9001, START + 9));
    CHECK_EQ_U64(test, keep_bench_refused(), NOTICE_REASON_FULL);
    CHECK(test, end_from(5, 1));
    CHECK(test, keep_bench_raise(MACHINE, 0, 9001, START + 9));
    CHECK(test, keep_bench_is_open(MACHINE, 0));
    CHECK_EQ_U64(test, keep_bench_row(MACHINE, 0)->kept.number, 1);
}

CTEST_SUITE("notice_keep_room", {"a_full_list_never_drops_what_waits_for_a_person", t_a_full_list_never_drops_what_waits_for_a_person},
            {"the_last_place_is_for_the_entry_of_the_full_list", t_the_last_place_is_for_the_entry_of_the_full_list},
            {"a_change_needs_no_new_place", t_a_change_needs_no_new_place},
            {"sixteen_places_wait_for_answers_and_for_what_may_sound", t_sixteen_places_wait_for_answers_and_for_what_may_sound},
            {"the_entry_of_the_full_list_leaves_when_there_is_room", t_the_entry_of_the_full_list_leaves_when_there_is_room},
            {"nobody_else_ends_the_entry_of_the_full_list", t_nobody_else_ends_the_entry_of_the_full_list},
            {"what_was_refused_for_room_can_come_again", t_what_was_refused_for_room_can_come_again},
            {"what_comes_back_needs_room_too", t_what_comes_back_needs_room_too})
