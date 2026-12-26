#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/members/people_book/tests/people_book_bench.h"

enum { ANNA = PEOPLE_BENCH_ANNA, BEN = 2, CARL = 3, HOUR_S = 3600, UNKNOWN_S = 60 };

static const int64_t second = PEOPLE_BENCH_SECOND;

static bool judged_with_anna(void) {
    return people_book_bench_open(true) && people_book_bench_one_owner(ANNA) && people_book_bench_add(ANNA, ANNA, 0) &&
           people_book_bench_code(ANNA);
}

static bool invite_for(uint32_t invite, uint32_t address, int64_t lasts_us) {
    people_invite_made event = people_book_bench_inviting(invite, address);
    people_bench_text text = people_book_bench_text(address);
    event.until_us = people_bench_t0 + lasts_us;
    return people_book_bench_invite_with(&event, &text);
}

static uint32_t wake_s(void) {
    return people_book_bench_run()->wake_s;
}

static void t_an_invitation_asks_for_the_clock(ctest_t *test) {
    CHECK(test, judged_with_anna());
    CHECK_EQ_U64(test, wake_s(), 0);
    CHECK(test, invite_for(1, BEN, HOUR_S * second * 2));
    CHECK_EQ_U64(test, wake_s(), HOUR_S);
    CHECK(test, invite_for(2, CARL, 9 * second));
    CHECK_EQ_U64(test, wake_s(), 9);
    people_book_bench_at(people_bench_t0 + 8 * second + 1);
    CHECK(test, people_book_bench_tick());
    CHECK_EQ_U64(test, wake_s(), 1);
    CHECK_EQ_U64(test, people_book_bench_lists().invites->count, 2);
    people_book_bench_at(people_bench_t0 + 9 * second);
    CHECK(test, people_book_bench_tick());
    CHECK_EQ_U64(test, people_book_bench_lists().invites->count, 1);
    CHECK_EQ_U64(test, wake_s(), HOUR_S);
    people_book_bench_at(INT64_MIN);
    CHECK(test, people_book_bench_tick());
    CHECK_EQ_U64(test, wake_s(), UNKNOWN_S);
}

static void t_a_yes_asks_for_the_next_second(ctest_t *test) {
    people_bench_wish wish = {.kind = ACTS_INTO_TEAM, .whose = BEN, .project = 7, .agreer = ANNA};
    acts_accepted yes;
    CHECK(test, judged_with_anna());
    CHECK(test, invite_for(1, BEN, HOUR_S * second * 2));
    CHECK(test, people_book_bench_add(BEN, BEN, 1));
    yes = people_book_bench_yes(&wish);
    CHECK(test, people_book_bench_accept(&yes));
    CHECK_EQ_U64(test, wake_s(), 1);
    wish.project = 8;
    yes = people_book_bench_yes(&wish);
    CHECK(test, people_book_bench_accept(&yes));
    CHECK(test, people_book_bench_tick());
    CHECK_EQ_U64(test, wake_s(), 1);
    CHECK_EQ_U64(test, people_book_bench_lists().teams->count, 1);
    CHECK(test, people_book_bench_tick());
    CHECK_EQ_U64(test, wake_s(), 0);
    CHECK_EQ_U64(test, people_book_bench_lists().teams->count, 2);
    wish.agreer = BEN;
    yes = people_book_bench_yes(&wish);
    CHECK(test, people_book_bench_accept(&yes));
    CHECK_EQ_U64(test, wake_s(), 0);
}

static void t_a_start_asks_for_the_clock_again(ctest_t *test) {
    CHECK(test, judged_with_anna() && people_book_bench_start(2) && wake_s() == 0u);
    CHECK(test, people_book_bench_one_owner(ANNA) && invite_for(1, BEN, 30 * second) && people_book_bench_start(3));
    CHECK_EQ_U64(test, wake_s(), 30);
}

static void t_the_second_half_of_the_people_asks_for_a_second(ctest_t *test) {
    CHECK(test, people_book_bench_open_with_anna());
    for (uint32_t person = BEN; person <= PEOPLE_MOST; person++) CHECK(test, people_book_bench_bring(person, person));
    CHECK(test, people_book_bench_start(2) && people_book_bench_one_owner(ANNA) && wake_s() == 1u);
    CHECK(test, people_book_bench_tick() && wake_s() == 0u);
}

static void t_the_probe_names_the_clock_and_its_wake(ctest_t *test) {
    CHECK(test, strcmp(people_book_clock_probe.selector, "members.run") == 0);
    CHECK_EQ_U64(test, people_book_clock_probe.wake_offset, offsetof(people_run, wake_s));
    CHECK(test, people_book_clock_probe.need == people_book_need_view);
}

CTEST_SUITE("people_book_wake", {"an_invitation_asks_for_the_clock", t_an_invitation_asks_for_the_clock},
            {"a_yes_asks_for_the_next_second", t_a_yes_asks_for_the_next_second},
            {"a_start_asks_for_the_clock_again", t_a_start_asks_for_the_clock_again},
            {"the_second_half_of_the_people_asks_for_a_second", t_the_second_half_of_the_people_asks_for_a_second},
            {"the_probe_names_the_clock_and_its_wake", t_the_probe_names_the_clock_and_its_wake})
