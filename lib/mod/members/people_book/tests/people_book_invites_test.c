#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/members/people_book/tests/people_book_bench.h"

enum { ANNA = PEOPLE_BENCH_ANNA, BEN = 2, CARL = 3, DORA = 4, SOMEBODY = 100, NOBODY = 999 };

static const int64_t second = PEOPLE_BENCH_SECOND;

static uint32_t open_count(void) {
    return people_book_bench_lists().invites->count;
}

static uint32_t ended_how(uint32_t which, uint32_t *why) {
    people_invite_ended ended = {.how = 0};
    if (!people_book_bench_said(PEOPLE_BENCH_INVITE_ENDED, which, &ended, sizeof ended)) return 0;
    *why = ended.why;
    return ended.how;
}

static void t_an_invitation_works_once(ctest_t *test) {
    uint32_t why = 9;
    CHECK(test, people_book_bench_open_with_anna() && people_book_bench_invite(1, BEN));
    CHECK_EQ_U64(test, open_count(), 1);
    CHECK(test, people_book_bench_add(BEN, BEN, 1));
    CHECK(test, people_book_bench_is_here(BEN));
    CHECK(test, !people_book_bench_is_owner(BEN));
    CHECK_EQ_U64(test, ended_how(0, &why), PEOPLE_INVITE_USED);
    CHECK_EQ_U64(test, why, 0);
    CHECK_EQ_U64(test, open_count(), 0);
    CHECK(test, people_book_bench_remove(BEN, ANNA, PEOPLE_TAKEN_OUT));
    CHECK(test, people_book_bench_add(CARL + 1, BEN, 1));
    CHECK(test, !people_book_bench_is_here(CARL + 1));
}

static void t_an_invitation_ends_after_seven_days(ctest_t *test) {
    for (uint32_t over = 0; over < 2; over++) {
        CHECK(test, people_book_bench_open_with_anna() && people_book_bench_invite(1, BEN));
        people_book_bench_at(people_bench_t0 + people_bench_week_us - (over == 0u ? second : 0));
        CHECK(test, people_book_bench_add(BEN, BEN, 1) && people_book_bench_is_here(BEN) == (over == 0u));
        CHECK_EQ_U64(test, open_count(), over);
    }
}

static void t_the_clock_ends_an_invitation_that_is_over(ctest_t *test) {
    uint32_t why = 9;
    CHECK(test, people_book_bench_open_with_anna() && people_book_bench_invite(1, BEN));
    people_book_bench_at(INT64_MIN);
    CHECK(test, people_book_bench_tick() && open_count() == 1u);
    people_book_bench_at(people_bench_t0 + people_bench_week_us - 1);
    CHECK(test, people_book_bench_tick() && open_count() == 1u);
    people_book_bench_at(people_bench_t0 + people_bench_week_us);
    CHECK(test, people_book_bench_tick() && open_count() == 0u);
    CHECK_EQ_U64(test, ended_how(0, &why), PEOPLE_INVITE_LATE);
    CHECK_EQ_U64(test, why, 0);
}

static void t_an_invitation_may_end_earlier_and_never_without_a_time(ctest_t *test) {
    people_invite_made event = people_book_bench_inviting(1, BEN);
    people_bench_text text = people_book_bench_text(BEN);
    event.until_us = people_bench_t0 + second;
    CHECK(test, people_book_bench_open_with_anna());
    CHECK(test, people_book_bench_invite_with(&event, &text));
    people_book_bench_at(INT64_MIN);
    CHECK(test, people_book_bench_add(BEN, BEN, 1));
    CHECK(test, !people_book_bench_is_here(BEN));
    event.invite = 2;
    CHECK(test, people_book_bench_invite_with(&event, &text));
    CHECK_EQ_U64(test, open_count(), 1);
    people_book_bench_at(people_bench_t0 + second);
    CHECK(test, people_book_bench_add(CARL, BEN, 1));
    CHECK(test, !people_book_bench_is_here(CARL));
    event.invite = 3;
    CHECK(test, people_book_bench_invite_with(&event, &text));
    CHECK_EQ_U64(test, people_invite_of(people_book_bench_lists().invites, 3), NULL);
}

static void t_an_invitation_is_for_one_address(ctest_t *test) {
    CHECK(test, people_book_bench_open_with_anna() && people_book_bench_invite(1, BEN));
    CHECK(test, people_book_bench_add(CARL, CARL, 1) && !people_book_bench_is_here(CARL));
    CHECK_EQ_U64(test, people_book_bench_count(PEOPLE_BENCH_PERSON_REMOVED), 1);
    CHECK_EQ_U64(test, open_count(), 1);
}

static void t_nobody_comes_without_an_invitation_or_a_code(ctest_t *test) {
    CHECK(test, people_book_bench_open_with_anna());
    CHECK(test, people_book_bench_add(BEN, BEN, 0) && !people_book_bench_is_here(BEN));
    CHECK(test, people_book_bench_add(CARL, CARL, 1) && !people_book_bench_is_here(CARL));
    CHECK(test, people_book_bench_open(false) && people_book_bench_one_owner(ANNA));
    CHECK(test, people_book_bench_add(BEN, BEN, 0) && !people_book_bench_is_here(BEN));
}

static void t_the_list_alone_lets_nobody_in_beside_an_owner(ctest_t *test) {
    static const uint32_t both[] = {ANNA, BEN};
    CHECK(test, people_book_bench_open_with_anna() && people_book_bench_owners(both, 2, PEOPLE_BENCH_KEY));
    CHECK(test, people_book_bench_add(BEN, BEN, 0) && !people_book_bench_is_here(BEN));
}

static void t_only_an_owner_invites(ctest_t *test) {
    people_invite_made event = people_book_bench_inviting(2, CARL);
    people_bench_text text = people_book_bench_text(CARL);
    uint32_t why = 9;
    event.by_person = BEN;
    CHECK(test, people_book_bench_open_with_anna() && people_book_bench_bring(BEN, BEN));
    CHECK(test, people_book_bench_invite_with(&event, &text) && open_count() == 0u);
    CHECK_EQ_U64(test, ended_how(0, &why), PEOPLE_INVITE_WITHDRAWN);
    CHECK_EQ_U64(test, why, PEOPLE_INVITE_INVITER_GONE);
    event.invite = 3;
    event.by_person = SOMEBODY;
    CHECK(test, people_book_bench_invite_with(&event, &text) && open_count() == 0u);
}

static void t_the_same_address_again_withdraws_the_older_one(ctest_t *test) {
    uint32_t why = 9;
    CHECK(test, people_book_bench_open_with_anna() && people_book_bench_invite(1, BEN) && people_book_bench_invite(2, CARL));
    CHECK(test, people_book_bench_invite(3, BEN));
    CHECK_EQ_U64(test, people_book_bench_count(PEOPLE_BENCH_INVITE_ENDED), 1);
    CHECK_EQ_U64(test, ended_how(0, &why), PEOPLE_INVITE_WITHDRAWN);
    CHECK_EQ_U64(test, why, PEOPLE_INVITE_REPLACED);
    CHECK_EQ_U64(test, open_count(), 2);
    CHECK(test, people_book_bench_add(BEN, BEN, 1) && !people_book_bench_is_here(BEN));
    CHECK(test, people_book_bench_add(CARL, BEN, 3) && people_book_bench_is_here(CARL));
}

static void t_at_most_32_invitations_are_open(ctest_t *test) {
    CHECK(test, people_book_bench_open_with_anna());
    for (uint32_t invite = 1; invite <= PEOPLE_INVITES_MOST; invite++) CHECK(test, people_book_bench_invite(invite, SOMEBODY + invite));
    CHECK_EQ_U64(test, open_count(), PEOPLE_INVITES_MOST);
    CHECK(test, people_book_bench_invite(50, BEN));
    CHECK_EQ_U64(test, people_book_bench_count(PEOPLE_BENCH_INVITE_ENDED), 0);
    CHECK_EQ_U64(test, people_invite_of(people_book_bench_lists().invites, 50), NULL);
    CHECK_EQ_U64(test, open_count(), PEOPLE_INVITES_MOST);
    CHECK(test, people_book_bench_invite(51, SOMEBODY + 1));
    CHECK_EQ_U64(test, open_count(), PEOPLE_INVITES_MOST);
    people_book_bench_at(people_bench_t0 + people_bench_week_us);
    CHECK(test, people_book_bench_invite(52, BEN));
    CHECK_EQ_U64(test, open_count(), 1);
    CHECK_EQ_U64(test, people_book_bench_count(PEOPLE_BENCH_INVITE_ENDED), PEOPLE_INVITES_MOST);
}

static void t_a_number_of_an_invitation_is_never_given_twice(ctest_t *test) {
    CHECK(test, people_book_bench_open_with_anna() && people_book_bench_invite(5, BEN));
    CHECK(test, people_book_bench_invite(5, CARL) && people_book_bench_invite(4, CARL) && open_count() == 1u);
    CHECK(test, people_book_bench_invite(6, CARL) && open_count() == 2u);
}

static void t_who_is_removed_takes_the_own_invitations_along(ctest_t *test) {
    static const uint32_t both[] = {ANNA, BEN};
    people_bench_wish wish = {.kind = ACTS_NEW_OWNER, .whose = BEN, .agreer = ANNA};
    people_invite_made event = people_book_bench_inviting(3, SOMEBODY);
    people_bench_text text = people_book_bench_text(SOMEBODY);
    people_invite_ended first = {.why = 0};
    people_invite_ended other = {.why = 0};
    event.by_person = BEN;
    CHECK(test, people_book_bench_open_with_anna());
    CHECK(test, people_book_bench_bring(BEN, BEN));
    CHECK(test, people_book_bench_owners(both, 2, PEOPLE_BENCH_KEY));
    CHECK_EQ_U64(test, people_book_bench_agree(&wish), ACTS_DONE);
    CHECK(test, people_book_bench_invite_with(&event, &text));
    CHECK(test, people_book_bench_invite(4, BEN));
    CHECK(test, people_book_bench_invite(5, CARL));
    CHECK(test, people_book_bench_remove(BEN, ANNA, PEOPLE_TAKEN_OUT));
    CHECK_EQ_U64(test, open_count(), 1);
    CHECK(test, people_book_bench_said(PEOPLE_BENCH_INVITE_ENDED, 0, &first, sizeof first));
    CHECK_EQ_U64(test, first.invite, 3);
    CHECK_EQ_U64(test, first.why, PEOPLE_INVITE_INVITER_GONE);
    CHECK_EQ_U64(test, first.by_person, ANNA);
    CHECK(test, people_book_bench_said(PEOPLE_BENCH_INVITE_ENDED, 1, &other, sizeof other));
    CHECK_EQ_U64(test, other.invite, 4);
    CHECK_EQ_U64(test, other.why, PEOPLE_INVITE_BY_HAND);
    CHECK_EQ_U64(test, other.by_person, ANNA);
}

static void t_an_invitation_outlives_the_right_of_who_made_it(ctest_t *test) {
    CHECK(test, people_book_bench_open_with_anna() && people_book_bench_invite(1, BEN));
    CHECK(test, people_book_bench_one_owner(CARL) && !people_book_bench_is_owner(ANNA));
    CHECK(test, people_book_bench_invite(2, CARL) && open_count() == 1u);
    CHECK(test, people_book_bench_add(BEN, BEN, 1) && people_book_bench_is_here(BEN));
}

static bool moved_by(uint32_t by_person) {
    people_invite_sealed event = people_book_bench_sealing_invite(2, SOMEBODY, PEOPLE_BENCH_KEY);
    people_bench_text text = people_book_bench_text(SOMEBODY);
    event.why = PEOPLE_NEW_TEXT;
    event.by_person = by_person;
    return people_book_bench_open_with_anna() && people_book_bench_bring(BEN, BEN) && people_book_bench_invite(2, CARL) &&
           people_book_bench_invite(3, DORA) && people_book_bench_seal_invite_with(&event, &text);
}

static void t_only_an_owner_sends_an_invitation_to_another_address(ctest_t *test) {
    static const uint32_t others[] = {BEN, NOBODY};
    for (uint32_t index = 0; index < sizeof others / sizeof others[0]; index++) {
        people_invite_ended ended = {.invite = 0};
        CHECK(test, moved_by(others[index]));
        CHECK(test, people_book_bench_said(PEOPLE_BENCH_INVITE_ENDED, 0, &ended, sizeof ended));
        CHECK_EQ_U64(test, ended.invite, 2);
        CHECK_EQ_U64(test, ended.by_person, others[index]);
        CHECK_EQ_U64(test, ended.how, PEOPLE_INVITE_WITHDRAWN);
        CHECK_EQ_U64(test, ended.why, PEOPLE_INVITE_BY_HAND);
        CHECK_EQ_U64(test, open_count(), 1);
        CHECK(test, people_book_bench_add(CARL, SOMEBODY, 2));
        CHECK(test, !people_book_bench_is_here(CARL));
    }
    CHECK(test, moved_by(ANNA));
    CHECK_EQ_U64(test, open_count(), 2);
    CHECK(test, people_book_bench_add(CARL, SOMEBODY, 2));
    CHECK(test, people_book_bench_is_here(CARL));
}

static void t_a_new_key_of_the_machine_ends_no_invitation(ctest_t *test) {
    people_invite_sealed event = people_book_bench_sealing_invite(1, CARL, PEOPLE_BENCH_KEY);
    people_bench_text text = people_book_bench_text(CARL);
    event.why = PEOPLE_NEW_KEY_VERSION;
    CHECK(test, people_book_bench_open_with_anna() && people_book_bench_invite(1, CARL));
    CHECK(test, people_book_bench_seal_invite_with(&event, &text) && open_count() == 1u);
    CHECK(test, people_book_bench_add(CARL, CARL, 1) && people_book_bench_is_here(CARL));
}

CTEST_SUITE("people_book_invites", {"an_invitation_works_once", t_an_invitation_works_once},
            {"an_invitation_ends_after_seven_days", t_an_invitation_ends_after_seven_days},
            {"the_clock_ends_an_invitation_that_is_over", t_the_clock_ends_an_invitation_that_is_over},
            {"an_invitation_may_end_earlier_and_never_without_a_time", t_an_invitation_may_end_earlier_and_never_without_a_time},
            {"an_invitation_is_for_one_address", t_an_invitation_is_for_one_address},
            {"nobody_comes_without_an_invitation_or_a_code", t_nobody_comes_without_an_invitation_or_a_code},
            {"the_list_alone_lets_nobody_in_beside_an_owner", t_the_list_alone_lets_nobody_in_beside_an_owner},
            {"only_an_owner_invites", t_only_an_owner_invites},
            {"only_an_owner_sends_an_invitation_to_another_address", t_only_an_owner_sends_an_invitation_to_another_address},
            {"a_new_key_of_the_machine_ends_no_invitation", t_a_new_key_of_the_machine_ends_no_invitation},
            {"the_same_address_again_withdraws_the_older_one", t_the_same_address_again_withdraws_the_older_one},
            {"at_most_32_invitations_are_open", t_at_most_32_invitations_are_open},
            {"a_number_of_an_invitation_is_never_given_twice", t_a_number_of_an_invitation_is_never_given_twice},
            {"an_invitation_outlives_the_right_of_who_made_it", t_an_invitation_outlives_the_right_of_who_made_it},
            {"who_is_removed_takes_the_own_invitations_along", t_who_is_removed_takes_the_own_invitations_along})
