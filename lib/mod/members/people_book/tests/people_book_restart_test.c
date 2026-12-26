#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/members/people_book/tests/people_book_bench.h"

enum { ANNA = PEOPLE_BENCH_ANNA, BEN = 2, CARL = 3, DORA = 4, PLACES = 15, GARDEN = 7 };

typedef struct story {
    uint32_t place;
    uint32_t crash;
    uint32_t done;
    bool holds;
} story;

static const uint32_t anna_and_ben[] = {ANNA, BEN};
static people_book_state before;
static people_book_state after;
static people_book_state whole;

static bool same_lists(const people_book_state *one, const people_book_state *other) {
    return memcmp(&one->members, &other->members, sizeof one->members) == 0 && memcmp(&one->teams, &other->teams, sizeof one->teams) == 0 &&
           memcmp(&one->invites, &other->invites, sizeof one->invites) == 0 && memcmp(&one->owners, &other->owners, sizeof one->owners) == 0 &&
           memcmp(&one->agreed, &other->agreed, sizeof one->agreed) == 0;
}

static void forget_numbers(people_book_state *state) {
    for (uint32_t index = 0; index < state->members.count; index++) {
        memset(state->members.rows[index].made_by, 0, sizeof state->members.rows[index].made_by);
    }
}

static void then(story *told, bool stepped) {
    acts_ended ended;
    told->holds = told->holds && stepped;
    if (people_book_bench_said(PEOPLE_BENCH_ACT_ENDED, 0, &ended, sizeof ended) && ended.how == ACTS_DONE) told->done++;
    if (told->place++ != told->crash) return;
    people_book_bench_copy(&before);
    told->holds = told->holds && people_book_bench_start(2);
    people_book_bench_copy(&after);
    told->holds = told->holds && same_lists(&before, &after) && people_book_bench_owners(anna_and_ben, 2, PEOPLE_BENCH_KEY);
}

static void agree(story *told, const people_bench_wish *wish) {
    acts_accepted yes = people_book_bench_yes(wish);
    then(told, people_book_bench_accept(&yes));
    then(told, people_book_bench_tick());
}

static story tell(uint32_t crash) {
    people_bench_wish owner = {.kind = ACTS_NEW_OWNER, .whose = BEN, .agreer = ANNA};
    people_bench_wish team = {.kind = ACTS_INTO_TEAM, .whose = CARL, .project = GARDEN, .agreer = ANNA};
    story told = {.crash = crash, .holds = people_book_bench_open(false)};
    then(&told, people_book_bench_owners(anna_and_ben, 2, PEOPLE_BENCH_KEY));
    then(&told, people_book_bench_add(ANNA, ANNA, 0));
    then(&told, people_book_bench_code(ANNA));
    then(&told, people_book_bench_invite(1, BEN));
    then(&told, people_book_bench_add(BEN, BEN, 1));
    agree(&told, &owner);
    then(&told, people_book_bench_invite(2, CARL));
    then(&told, people_book_bench_add(CARL, CARL, 2));
    agree(&told, &team);
    then(&told, people_book_bench_invite(3, DORA));
    then(&told, people_book_bench_remove(ANNA, BEN, PEOPLE_TAKEN_OUT));
    then(&told, people_book_bench_remove(BEN, BEN, PEOPLE_LEFT));
    then(&told, people_book_bench_tick());
    return told;
}

static void t_a_restart_at_every_event_gives_the_same_list(ctest_t *test) {
    CHECK(test, tell(PLACES).holds);
    people_book_bench_copy(&whole);
    forget_numbers(&whole);
    for (uint32_t crash = 0; crash < PLACES; crash++) {
        story told = tell(crash);
        people_lists lists = people_book_bench_lists();
        CHECK(test, told.holds);
        CHECK_EQ_U64(test, told.place, PLACES);
        CHECK_EQ_U64(test, told.done, 2);
        people_book_bench_copy(&after);
        forget_numbers(&after);
        CHECK(test, same_lists(&whole, &after));
        CHECK_EQ_U64(test, lists.members->count, 2);
        CHECK_EQ_U64(test, lists.invites->count, 0);
        CHECK(test, people_book_bench_is_owner(BEN));
        CHECK(test, people_in_team(&lists, CARL, GARDEN));
    }
}

CTEST_SUITE("people_book_restart", {"a_restart_at_every_event_gives_the_same_list", t_a_restart_at_every_event_gives_the_same_list})
