#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/members/people_book/tests/people_book_bench.h"

enum { ANNA = PEOPLE_BENCH_ANNA, BEN = 2, CARL = 3, GARDEN = 7, KITCHEN = 8 };

static people_bench_wish team_wish(uint32_t whose, uint32_t project) {
    return (people_bench_wish){.kind = ACTS_INTO_TEAM, .whose = whose, .project = project, .agreer = ANNA};
}

static bool in_team(uint32_t person, uint32_t project) {
    people_lists lists = people_book_bench_lists();
    return people_in_team(&lists, person, project);
}

static bool open_with_ben_and_carl(void) {
    return people_book_bench_open_with_anna() && people_book_bench_bring(BEN, BEN) && people_book_bench_bring(CARL, CARL);
}

static void t_only_an_owner_takes_somebody_into_a_team(ctest_t *test) {
    people_team_joined forged = {.act = 9, .person = BEN, .project = GARDEN};
    people_bench_wish wish = team_wish(BEN, GARDEN);
    CHECK(test, open_with_ben_and_carl());
    CHECK(test, people_book_bench_step(PEOPLE_BENCH_TEAM_JOINED, &forged, sizeof forged) && !in_team(BEN, GARDEN));
    CHECK_EQ_U64(test, people_book_bench_count(PEOPLE_BENCH_TEAM_LEFT), 1);
    wish.agreer = CARL;
    CHECK_EQ_U64(test, people_book_bench_agree(&wish), ACTS_FAILED);
    CHECK(test, people_book_bench_tick() && !in_team(BEN, GARDEN));
    wish.agreer = ANNA;
    CHECK_EQ_U64(test, people_book_bench_agree(&wish), ACTS_DONE);
    CHECK(test, in_team(BEN, GARDEN));
    CHECK_EQ_U64(test, people_book_bench_lists().teams->rows[0].since_us, people_bench_t0);
    CHECK(test, people_book_bench_step(PEOPLE_BENCH_TEAM_JOINED, &forged, sizeof forged) && in_team(BEN, GARDEN));
    CHECK_EQ_U64(test, people_book_bench_lists().teams->count, 1);
}

static void t_a_person_of_one_team_is_not_in_another(ctest_t *test) {
    people_bench_wish wish = team_wish(BEN, GARDEN);
    CHECK(test, open_with_ben_and_carl() && people_book_bench_agree(&wish) == ACTS_DONE);
    CHECK(test, in_team(BEN, GARDEN) && !in_team(BEN, KITCHEN) && !in_team(CARL, GARDEN) && !in_team(BEN, 0));
}

static void t_a_yes_whose_reference_names_somebody_else_opens_nothing(ctest_t *test) {
    people_bench_wish wish = team_wish(BEN, GARDEN);
    acts_ended ended = {.how = 0};
    acts_accepted yes;
    CHECK(test, open_with_ben_and_carl());
    yes = people_book_bench_yes(&wish);
    yes.reference = (uint64_t)GARDEN << 32 | CARL;
    CHECK(test, people_book_bench_accept(&yes) && people_book_bench_tick());
    CHECK(test, people_book_bench_said(PEOPLE_BENCH_ACT_ENDED, 0, &ended, sizeof ended));
    CHECK_EQ_U64(test, ended.how, ACTS_FAILED);
    CHECK(test, !in_team(BEN, GARDEN) && !in_team(CARL, GARDEN));
}

static void t_a_yes_for_one_team_opens_no_other(ctest_t *test) {
    people_bench_wish wish = team_wish(BEN, GARDEN);
    acts_accepted yes;
    CHECK(test, open_with_ben_and_carl());
    yes = people_book_bench_yes(&wish);
    yes.reference = (uint64_t)KITCHEN << 32 | BEN;
    CHECK(test, people_book_bench_accept(&yes));
    CHECK(test, people_book_bench_tick());
    CHECK(test, !in_team(BEN, GARDEN));
    CHECK(test, !in_team(BEN, KITCHEN));
    CHECK_EQ_U64(test, people_book_bench_agreed()->count, 0);
    yes = people_book_bench_yes(&wish);
    yes.whose = CARL;
    CHECK(test, people_book_bench_accept(&yes));
    CHECK(test, people_book_bench_tick());
    CHECK(test, !in_team(BEN, GARDEN));
    CHECK(test, !in_team(CARL, GARDEN));
}

static void t_a_joining_that_is_not_the_agreed_one_is_taken_back(ctest_t *test) {
    people_bench_wish wish = team_wish(BEN, GARDEN);
    people_team_joined other = {.person = BEN, .project = KITCHEN};
    acts_accepted yes;
    CHECK(test, open_with_ben_and_carl());
    yes = people_book_bench_yes(&wish);
    other.act = yes.act;
    CHECK(test, people_book_bench_accept(&yes));
    CHECK(test, people_book_bench_step(PEOPLE_BENCH_TEAM_JOINED, &other, sizeof other));
    CHECK(test, !in_team(BEN, KITCHEN));
    wish.project = 0;
    CHECK(test, people_book_bench_tick());
    CHECK(test, in_team(BEN, GARDEN));
    CHECK_EQ_U64(test, people_book_bench_agree(&wish), ACTS_FAILED);
}

static void t_an_owner_is_in_every_team(ctest_t *test) {
    people_team_joined forged = {.act = 9, .person = ANNA, .project = GARDEN};
    CHECK(test, open_with_ben_and_carl() && in_team(ANNA, GARDEN) && in_team(ANNA, KITCHEN));
    CHECK_EQ_U64(test, people_book_bench_lists().teams->count, 0);
    CHECK(test, people_book_bench_step(PEOPLE_BENCH_TEAM_JOINED, &forged, sizeof forged));
    CHECK_EQ_U64(test, people_book_bench_lists().teams->count, 0);
    CHECK(test, people_book_bench_owners(NULL, 0, PEOPLE_BENCH_KEY) && !in_team(ANNA, GARDEN));
}

static void t_an_agent_is_in_none(ctest_t *test) {
    people_bench_wish wish = team_wish(BEN, GARDEN);
    people_lists lists = people_book_bench_lists();
    CHECK(test, open_with_ben_and_carl() && people_book_bench_agree(&wish) == ACTS_DONE);
    CHECK(test, people_asker_in_team(&lists, (people_asker){BEN, ACTS_ASKER_PERSON}, GARDEN));
    CHECK(test, !people_asker_in_team(&lists, (people_asker){BEN, ACTS_ASKER_AGENT}, GARDEN));
    CHECK(test, !people_asker_in_team(&lists, (people_asker){ANNA, ACTS_ASKER_AGENT}, GARDEN));
    CHECK(test, !people_asker_in_team(&lists, (people_asker){ANNA, ACTS_ASKER_MACHINE}, GARDEN));
    CHECK(test, !people_asker_in_team(&lists, (people_asker){ANNA, 0}, GARDEN) && !in_team(0, GARDEN));
}

static void t_a_removed_person_leaves_all_teams_in_the_same_step(ctest_t *test) {
    people_bench_wish wish = team_wish(BEN, GARDEN);
    people_team_left left = {.why = 0};
    CHECK(test, open_with_ben_and_carl());
    for (uint32_t project = 1; project <= PEOPLE_TEAMS_PER_PERSON; project++) {
        wish.project = project;
        CHECK_EQ_U64(test, people_book_bench_agree(&wish), ACTS_DONE);
    }
    wish.project = PEOPLE_TEAMS_PER_PERSON + 1;
    CHECK_EQ_U64(test, people_book_bench_agree(&wish), ACTS_FAILED);
    wish.whose = CARL;
    CHECK_EQ_U64(test, people_book_bench_agree(&wish), ACTS_DONE);
    CHECK(test, people_book_bench_remove(BEN, ANNA, PEOPLE_TAKEN_OUT));
    CHECK_EQ_U64(test, people_book_bench_count(PEOPLE_BENCH_TEAM_LEFT), PEOPLE_TEAMS_PER_PERSON);
    CHECK(test, people_book_bench_said(PEOPLE_BENCH_TEAM_LEFT, 0, &left, sizeof left) && left.why == PEOPLE_TEAM_REMOVED);
    CHECK(test, left.by_person == ANNA && people_book_bench_count(PEOPLE_BENCH_GONE) == 1u);
    CHECK(test, people_book_bench_lists().teams->count == 1u && in_team(CARL, wish.project));
}

static void t_who_left_is_out_of_this_team_only(ctest_t *test) {
    people_bench_wish wish = team_wish(BEN, GARDEN);
    people_team_left left = {.person = BEN, .project = KITCHEN, .by_person = BEN, .why = PEOPLE_TEAM_WENT};
    CHECK(test, open_with_ben_and_carl() && people_book_bench_agree(&wish) == ACTS_DONE);
    wish.project = KITCHEN;
    CHECK_EQ_U64(test, people_book_bench_agree(&wish), ACTS_DONE);
    CHECK_EQ_U64(test, people_book_bench_agree(&wish), ACTS_FAILED);
    CHECK(test, people_book_bench_step(PEOPLE_BENCH_TEAM_LEFT, &left, sizeof left));
    CHECK(test, in_team(BEN, GARDEN) && !in_team(BEN, KITCHEN));
}

static void t_a_yes_for_somebody_who_is_gone_does_nothing(ctest_t *test) {
    people_bench_wish wish = team_wish(BEN, GARDEN);
    acts_accepted yes;
    CHECK(test, open_with_ben_and_carl());
    yes = people_book_bench_yes(&wish);
    CHECK(test, people_book_bench_accept(&yes) && people_book_bench_agreed()->count == 1u);
    CHECK(test, people_book_bench_remove(BEN, ANNA, PEOPLE_ERASED) && people_book_bench_agreed()->count == 0u);
    CHECK_EQ_U64(test, people_book_bench_agree(&wish), ACTS_FAILED);
    CHECK_EQ_U64(test, people_book_bench_lists().teams->count, 0);
}

static void t_a_yes_ends_with_the_right_of_who_gave_it(ctest_t *test) {
    static const uint32_t both[] = {ANNA, BEN};
    people_bench_wish owner = {.kind = ACTS_NEW_OWNER, .whose = BEN, .agreer = ANNA};
    people_bench_wish wish = team_wish(CARL, GARDEN);
    acts_accepted yes;
    CHECK(test, open_with_ben_and_carl() && people_book_bench_owners(both, 2, PEOPLE_BENCH_KEY));
    CHECK_EQ_U64(test, people_book_bench_agree(&owner), ACTS_DONE);
    yes = people_book_bench_yes(&wish);
    CHECK(test, people_book_bench_accept(&yes) && people_book_bench_remove(ANNA, BEN, PEOPLE_TAKEN_OUT));
    CHECK(test, people_book_bench_tick() && !in_team(CARL, GARDEN) && people_book_bench_agreed()->count == 0u);
}

CTEST_SUITE("people_book_teams", {"only_an_owner_takes_somebody_into_a_team", t_only_an_owner_takes_somebody_into_a_team},
            {"a_person_of_one_team_is_not_in_another", t_a_person_of_one_team_is_not_in_another},
            {"a_yes_whose_reference_names_somebody_else_opens_nothing", t_a_yes_whose_reference_names_somebody_else_opens_nothing},
            {"a_yes_for_one_team_opens_no_other", t_a_yes_for_one_team_opens_no_other},
            {"a_joining_that_is_not_the_agreed_one_is_taken_back", t_a_joining_that_is_not_the_agreed_one_is_taken_back},
            {"an_owner_is_in_every_team", t_an_owner_is_in_every_team}, {"an_agent_is_in_none", t_an_agent_is_in_none},
            {"a_removed_person_leaves_all_teams_in_the_same_step", t_a_removed_person_leaves_all_teams_in_the_same_step},
            {"who_left_is_out_of_this_team_only", t_who_left_is_out_of_this_team_only},
            {"a_yes_ends_with_the_right_of_who_gave_it", t_a_yes_ends_with_the_right_of_who_gave_it},
            {"a_yes_for_somebody_who_is_gone_does_nothing", t_a_yes_for_somebody_who_is_gone_does_nothing})
