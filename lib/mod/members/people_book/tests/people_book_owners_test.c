#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/members/people_book/tests/people_book_bench.h"

enum { ANNA = PEOPLE_BENCH_ANNA, BEN = 2, CARL = 3, MINUTES_10 = 600 };

static const uint32_t anna_and_ben[] = {ANNA, BEN};

static bool open_with_ben_on_the_list(void) {
    return people_book_bench_open_with_anna() && people_book_bench_bring(BEN, BEN) &&
           people_book_bench_owners(anna_and_ben, 2, PEOPLE_BENCH_KEY);
}

static people_bench_wish owner_wish(uint32_t whose) {
    return (people_bench_wish){.kind = ACTS_NEW_OWNER, .whose = whose, .agreer = ANNA};
}

static void t_an_address_on_the_list_alone_is_no_owner(ctest_t *test) {
    CHECK(test, people_book_bench_open(false));
    CHECK(test, people_book_bench_one_owner(ANNA));
    CHECK_EQ_U64(test, people_book_bench_lists().members->count, 0);
    CHECK_EQ_U64(test, people_book_bench_answer(ANNA, PEOPLE_BENCH_KEY), CALLER_NO_OWNER_YET);
    CHECK(test, people_book_bench_add(ANNA, ANNA, 0) && people_book_bench_is_here(ANNA));
    CHECK(test, !people_book_bench_is_owner(ANNA));
    CHECK(test, people_book_bench_one_owner(ANNA) && !people_book_bench_is_owner(ANNA));
    CHECK(test, people_book_bench_code(ANNA) && people_book_bench_is_owner(ANNA));
}

static void t_a_second_owner_needs_the_touch_of_the_first(ctest_t *test) {
    people_bench_wish wish = owner_wish(BEN);
    CHECK(test, open_with_ben_on_the_list());
    CHECK(test, !people_book_bench_is_owner(BEN));
    CHECK(test, people_book_bench_code(BEN) && people_book_bench_is_here(BEN) && !people_book_bench_is_owner(BEN));
    CHECK_EQ_U64(test, people_book_bench_agree(&wish), ACTS_DONE);
    CHECK(test, people_book_bench_is_owner(BEN) && people_book_bench_is_owner(ANNA));
}

static void t_a_member_on_the_list_becomes_an_owner_by_the_act(ctest_t *test) {
    people_bench_wish wish = owner_wish(BEN);
    people_owner_accepted said = {.act = 0};
    acts_accepted yes;
    CHECK(test, open_with_ben_on_the_list());
    yes = people_book_bench_yes(&wish);
    CHECK(test, people_book_bench_accept(&yes) && !people_book_bench_is_owner(BEN));
    CHECK(test, people_book_bench_tick() && people_book_bench_is_owner(BEN));
    CHECK(test, people_book_bench_said(PEOPLE_BENCH_OWNER_ACCEPTED, 0, &said, sizeof said));
    CHECK_EQ_U64(test, said.act, yes.act);
    CHECK_EQ_U64(test, said.person, BEN);
    CHECK_EQ_U64(test, said.how, PEOPLE_BY_TOUCH);
    CHECK_EQ_U64(test, people_book_bench_agreed()->count, 0);
    CHECK(test, people_book_bench_tick() && people_book_bench_count(PEOPLE_BENCH_OWNER_ACCEPTED) == 0u);
}

static void t_an_act_for_an_address_not_on_the_list_makes_no_owner(ctest_t *test) {
    people_bench_wish wish = owner_wish(BEN);
    CHECK(test, people_book_bench_open_with_anna() && people_book_bench_bring(BEN, BEN));
    CHECK_EQ_U64(test, people_book_bench_agree(&wish), ACTS_FAILED);
    CHECK(test, people_book_bench_is_here(BEN) && !people_book_bench_is_owner(BEN));
    CHECK_EQ_U64(test, people_book_bench_agreed()->count, 0);
}

static void t_an_act_with_the_digest_of_somebody_else_makes_no_owner(ctest_t *test) {
    people_bench_wish wish = owner_wish(BEN);
    acts_accepted yes;
    CHECK(test, open_with_ben_on_the_list());
    yes = people_book_bench_yes(&wish);
    people_book_bench_digest(ANNA, PEOPLE_BENCH_KEY, yes.subject_digest);
    CHECK(test, people_book_bench_accept(&yes) && people_book_bench_tick());
    CHECK(test, !people_book_bench_is_owner(BEN) && people_book_bench_agreed()->count == 0u);
}

static void t_a_yes_of_somebody_who_is_no_owner_makes_no_owner(ctest_t *test) {
    people_bench_wish wish = owner_wish(BEN);
    wish.agreer = CARL;
    CHECK(test, open_with_ben_on_the_list() && people_book_bench_bring(CARL, CARL));
    CHECK_EQ_U64(test, people_book_bench_agree(&wish), ACTS_FAILED);
    CHECK(test, people_book_bench_tick() && !people_book_bench_is_owner(BEN));
    wish.agreer = CARL + 1u;
    CHECK_EQ_U64(test, people_book_bench_agree(&wish), ACTS_FAILED);
    CHECK(test, people_book_bench_tick() && !people_book_bench_is_owner(BEN));
}

static void t_a_yes_is_good_for_ten_minutes(ctest_t *test) {
    static const int64_t second = PEOPLE_BENCH_SECOND;
    for (uint32_t late = 0; late < 2; late++) {
        people_bench_wish wish = owner_wish(BEN);
        acts_accepted yes;
        CHECK(test, open_with_ben_on_the_list());
        yes = people_book_bench_yes(&wish);
        CHECK(test, people_book_bench_accept(&yes));
        people_book_bench_at(INT64_MIN);
        CHECK(test, people_book_bench_tick() && !people_book_bench_is_owner(BEN) && people_book_bench_agreed()->count == 1u);
        people_book_bench_at(people_bench_t0 + (MINUTES_10 - 1 + (int64_t)late) * second);
        CHECK(test, people_book_bench_tick() && people_book_bench_is_owner(BEN) == (late == 0u));
        CHECK_EQ_U64(test, people_book_bench_agreed()->count, 0);
    }
}

static void t_a_yes_waits_for_the_owners_of_this_start(ctest_t *test) {
    people_bench_wish wish = owner_wish(BEN);
    acts_accepted yes;
    CHECK(test, open_with_ben_on_the_list());
    yes = people_book_bench_yes(&wish);
    CHECK(test, people_book_bench_accept(&yes) && people_book_bench_start(2));
    CHECK(test, people_book_bench_tick() && !people_book_bench_is_owner(BEN));
    CHECK(test, people_book_bench_one_owner(ANNA) && people_book_bench_tick());
    CHECK(test, !people_book_bench_is_owner(BEN) && people_book_bench_agreed()->count == 0u);
}

static void t_an_act_that_was_refused_after_the_yes_does_nothing(ctest_t *test) {
    people_bench_wish wish = owner_wish(BEN);
    acts_ended ended = {.how = ACTS_REFUSED, .asking_part = ACTS_PART_PEOPLE};
    acts_accepted yes;
    CHECK(test, open_with_ben_on_the_list());
    yes = people_book_bench_yes(&wish);
    ended.act = yes.act;
    ended.reference = yes.reference;
    CHECK(test, people_book_bench_accept(&yes));
    CHECK(test, people_book_bench_step(PEOPLE_BENCH_ACT_ENDED, &ended, sizeof ended) && people_book_bench_tick());
    CHECK(test, !people_book_bench_is_owner(BEN));
}

static void t_acts_of_other_kinds_and_parts_are_not_heard(ctest_t *test) {
    people_bench_wish wish = owner_wish(BEN);
    acts_accepted yes;
    CHECK(test, open_with_ben_on_the_list());
    yes = people_book_bench_yes(&wish);
    yes.kind = ACTS_KEY;
    CHECK(test, people_book_bench_accept(&yes) && people_book_bench_agreed()->count == 0u);
    yes.kind = ACTS_NEW_OWNER;
    yes.asking_part = ACTS_PART_KEYS;
    CHECK(test, people_book_bench_accept(&yes) && people_book_bench_agreed()->count == 0u);
    CHECK(test, people_book_bench_tick() && !people_book_bench_is_owner(BEN));
}

static void t_who_was_written_an_owner_without_the_right_is_out_again(ctest_t *test) {
    people_owner_accepted forged = {.act = 7, .person = BEN, .how = PEOPLE_BY_TOUCH};
    CHECK(test, open_with_ben_on_the_list());
    CHECK(test, people_book_bench_step(PEOPLE_BENCH_OWNER_ACCEPTED, &forged, sizeof forged));
    CHECK(test, !people_book_bench_is_here(BEN));
    CHECK(test, people_book_bench_is_owner(ANNA));
    CHECK_EQ_U64(test, people_book_bench_count(PEOPLE_BENCH_PERSON_REMOVED), 1);
}

static void t_a_code_does_not_help_who_is_not_on_the_list(ctest_t *test) {
    CHECK(test, people_book_bench_open_with_anna());
    CHECK(test, people_book_bench_bring(BEN, BEN));
    CHECK(test, people_book_bench_owners(NULL, 0, PEOPLE_BENCH_KEY));
    CHECK(test, !people_book_bench_is_owner(ANNA));
    CHECK(test, people_book_bench_code(BEN));
    CHECK(test, !people_book_bench_is_here(BEN));
}

static void t_a_touch_without_an_act_changes_nothing(ctest_t *test) {
    people_owner_accepted event = {.act = 0, .person = BEN, .how = PEOPLE_BY_TOUCH};
    CHECK(test, open_with_ben_on_the_list());
    CHECK(test, people_book_bench_step(PEOPLE_BENCH_OWNER_ACCEPTED, &event, sizeof event));
    CHECK(test, people_book_bench_is_here(BEN));
    CHECK(test, !people_book_bench_is_owner(BEN));
}

static void t_a_code_with_an_act_changes_nothing(ctest_t *test) {
    people_owner_accepted event = {.act = 1, .person = ANNA, .how = PEOPLE_BY_CODE};
    CHECK(test, people_book_bench_open(false));
    CHECK(test, people_book_bench_one_owner(ANNA));
    CHECK(test, people_book_bench_add(ANNA, ANNA, 0));
    CHECK(test, people_book_bench_step(PEOPLE_BENCH_OWNER_ACCEPTED, &event, sizeof event));
    CHECK(test, people_book_bench_is_here(ANNA));
    CHECK(test, !people_book_bench_is_owner(ANNA));
}

static void t_an_address_that_left_the_list_is_no_owner(ctest_t *test) {
    people_bench_wish wish = owner_wish(BEN);
    CHECK(test, open_with_ben_on_the_list() && people_book_bench_agree(&wish) == ACTS_DONE);
    CHECK(test, people_book_bench_start(2) && people_book_bench_one_owner(ANNA));
    CHECK(test, people_book_bench_is_owner(ANNA) && people_book_bench_is_here(BEN) && !people_book_bench_is_owner(BEN));
    CHECK(test, people_book_bench_owners(anna_and_ben, 2, PEOPLE_BENCH_KEY) && !people_book_bench_is_owner(BEN));
}

static void t_the_last_owner_stays(ctest_t *test) {
    people_bench_wish wish = owner_wish(BEN);
    CHECK(test, open_with_ben_on_the_list());
    for (uint8_t why = PEOPLE_TAKEN_OUT; why <= PEOPLE_ERASED; why++) {
        uint32_t by_person = why == PEOPLE_LEFT ? ANNA : BEN;
        CHECK(test, people_book_bench_remove(ANNA, by_person, why) && people_book_bench_is_owner(ANNA));
        CHECK_EQ_U64(test, people_book_bench_count(PEOPLE_BENCH_GONE), 0);
    }
    CHECK_EQ_U64(test, people_book_bench_agree(&wish), ACTS_DONE);
    CHECK(test, people_book_bench_remove(ANNA, BEN, PEOPLE_TAKEN_OUT) && !people_book_bench_is_here(ANNA));
    CHECK(test, people_book_bench_remove(BEN, BEN, PEOPLE_LEFT) && people_book_bench_is_owner(BEN));
}

static void t_the_last_owner_stays_also_when_written_out_by_the_own_hand(ctest_t *test) {
    CHECK(test, people_book_bench_open_with_anna());
    for (uint8_t why = PEOPLE_TAKEN_OUT; why <= PEOPLE_ERASED; why++) {
        CHECK(test, people_book_bench_remove(ANNA, ANNA, why) && people_book_bench_is_owner(ANNA));
        CHECK_EQ_U64(test, people_book_bench_count(PEOPLE_BENCH_GONE), 0);
    }
}

static void t_the_last_owner_stays_when_a_route_brings_the_same_number(ctest_t *test) {
    static const int64_t later_us[] = {1, PEOPLE_BENCH_SECOND, (int64_t)PEOPLE_BENCH_DAY_S * PEOPLE_BENCH_SECOND * 400};
    evtest *bench = &people_book_bench_kit()->bench;
    for (uint32_t index = 0; index < sizeof later_us / sizeof later_us[0]; index++) {
        uint64_t number;
        CHECK(test, people_book_bench_open(false) && people_book_bench_one_owner(ANNA) && people_book_bench_add(ANNA, ANNA, 0));
        number = evtest_next_seq(bench);
        CHECK(test, people_book_bench_code(ANNA) && people_book_bench_is_owner(ANNA));
        people_book_bench_at(people_bench_t0 + later_us[index]);
        evtest_set_source(bench, number);
        CHECK(test, people_book_bench_remove(ANNA, ANNA, PEOPLE_TAKEN_OUT) && people_book_bench_is_owner(ANNA));
        CHECK_EQ_U64(test, people_book_bench_count(PEOPLE_BENCH_GONE), 0);
        evtest_set_source(bench, 0);
    }
}

static void t_the_last_owner_stays_at_a_stamp_that_hides_the_number(ctest_t *test) {
    uint64_t number;
    CHECK(test, people_book_bench_open(false) && people_book_bench_one_owner(ANNA) && people_book_bench_add(ANNA, ANNA, 0));
    number = evtest_next_seq(&people_book_bench_kit()->bench);
    CHECK(test, people_book_bench_code(ANNA) && people_book_bench_is_owner(ANNA));
    people_book_bench_at(people_bench_t0 ^ (int64_t)number);
    CHECK(test, people_book_bench_remove(ANNA, ANNA, PEOPLE_TAKEN_OUT) && people_book_bench_is_owner(ANNA));
    CHECK_EQ_U64(test, people_book_bench_count(PEOPLE_BENCH_GONE), 0);
}

static void t_an_act_for_one_person_makes_no_other_an_owner(ctest_t *test) {
    static const uint32_t three[] = {ANNA, BEN, CARL};
    people_bench_wish wish = owner_wish(BEN);
    people_owner_accepted event = {.person = CARL, .how = PEOPLE_BY_TOUCH};
    acts_accepted yes;
    CHECK(test, open_with_ben_on_the_list() && people_book_bench_bring(CARL, CARL));
    CHECK(test, people_book_bench_owners(three, 3, PEOPLE_BENCH_KEY));
    yes = people_book_bench_yes(&wish);
    event.act = yes.act;
    CHECK(test, people_book_bench_accept(&yes));
    CHECK(test, people_book_bench_step(PEOPLE_BENCH_OWNER_ACCEPTED, &event, sizeof event));
    CHECK(test, !people_book_bench_is_owner(CARL) && people_book_bench_is_owner(ANNA));
    CHECK(test, people_book_bench_tick() && people_book_bench_is_owner(BEN));
}

static void t_after_an_empty_list_a_code_makes_the_first_owner_again(ctest_t *test) {
    CHECK(test, people_book_bench_open_with_anna());
    CHECK(test, people_book_bench_owners(NULL, 0, PEOPLE_BENCH_KEY) && !people_book_bench_is_owner(ANNA));
    CHECK(test, people_book_bench_one_owner(ANNA) && !people_book_bench_is_owner(ANNA));
    CHECK(test, people_book_bench_code(ANNA) && people_book_bench_is_owner(ANNA));
}

CTEST_SUITE("people_book_owners", {"an_address_on_the_list_alone_is_no_owner", t_an_address_on_the_list_alone_is_no_owner},
            {"a_second_owner_needs_the_touch_of_the_first", t_a_second_owner_needs_the_touch_of_the_first},
            {"a_member_on_the_list_becomes_an_owner_by_the_act", t_a_member_on_the_list_becomes_an_owner_by_the_act},
            {"an_act_for_an_address_not_on_the_list_makes_no_owner", t_an_act_for_an_address_not_on_the_list_makes_no_owner},
            {"an_act_with_the_digest_of_somebody_else_makes_no_owner", t_an_act_with_the_digest_of_somebody_else_makes_no_owner},
            {"a_yes_of_somebody_who_is_no_owner_makes_no_owner", t_a_yes_of_somebody_who_is_no_owner_makes_no_owner},
            {"a_yes_is_good_for_ten_minutes", t_a_yes_is_good_for_ten_minutes},
            {"a_yes_waits_for_the_owners_of_this_start", t_a_yes_waits_for_the_owners_of_this_start},
            {"an_act_that_was_refused_after_the_yes_does_nothing", t_an_act_that_was_refused_after_the_yes_does_nothing},
            {"acts_of_other_kinds_and_parts_are_not_heard", t_acts_of_other_kinds_and_parts_are_not_heard},
            {"who_was_written_an_owner_without_the_right_is_out_again", t_who_was_written_an_owner_without_the_right_is_out_again},
            {"a_code_does_not_help_who_is_not_on_the_list", t_a_code_does_not_help_who_is_not_on_the_list},
            {"a_touch_without_an_act_changes_nothing", t_a_touch_without_an_act_changes_nothing},
            {"a_code_with_an_act_changes_nothing", t_a_code_with_an_act_changes_nothing},
            {"an_address_that_left_the_list_is_no_owner", t_an_address_that_left_the_list_is_no_owner},
            {"after_an_empty_list_a_code_makes_the_first_owner_again", t_after_an_empty_list_a_code_makes_the_first_owner_again},
            {"the_last_owner_stays_also_when_written_out_by_the_own_hand", t_the_last_owner_stays_also_when_written_out_by_the_own_hand},
            {"the_last_owner_stays_when_a_route_brings_the_same_number",
             t_the_last_owner_stays_when_a_route_brings_the_same_number},
            {"the_last_owner_stays_at_a_stamp_that_hides_the_number", t_the_last_owner_stays_at_a_stamp_that_hides_the_number},
            {"an_act_for_one_person_makes_no_other_an_owner", t_an_act_for_one_person_makes_no_other_an_owner},
            {"the_last_owner_stays", t_the_last_owner_stays})
