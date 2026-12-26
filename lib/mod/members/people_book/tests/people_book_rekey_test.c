#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/members/people_book/tests/people_book_bench.h"

enum { ANNA = PEOPLE_BENCH_ANNA, BEN = 2, CARL = 3, DORA = 4, EVA = 5, NEXT_KEY = PEOPLE_BENCH_KEY + 1, CHANGES = 6 };

typedef struct lists_copy {
    people_members members;
    people_teams teams;
    people_invites invites;
    people_owners owners;
} lists_copy;

static const uint32_t anna_and_ben[] = {ANNA, BEN};
static lists_copy live;
static lists_copy whole;

static void take_copy(lists_copy *copy) {
    people_lists lists = people_book_bench_lists();
    copy->members = *lists.members;
    copy->teams = *lists.teams;
    copy->invites = *lists.invites;
    copy->owners = *lists.owners;
}

static bool open_before_the_change(void) {
    people_bench_wish owner = {.kind = ACTS_NEW_OWNER, .whose = BEN, .agreer = ANNA};
    people_bench_wish team = {.kind = ACTS_INTO_TEAM, .whose = CARL, .project = 7, .agreer = ANNA};
    return people_book_bench_open_with_anna() && people_book_bench_bring(BEN, BEN) && people_book_bench_bring(CARL, CARL) &&
           people_book_bench_owners(anna_and_ben, 2, PEOPLE_BENCH_KEY) && people_book_bench_agree(&owner) == ACTS_DONE &&
           people_book_bench_agree(&team) == ACTS_DONE && people_book_bench_invite(10, DORA) && people_book_bench_invite(11, EVA);
}

static uint32_t address_of(const char *sealed) {
    uint32_t address = 0;
    memcpy(&address, sealed, sizeof address);
    return address;
}

static bool change_one(void) {
    people_lists lists = people_book_bench_lists();
    for (uint32_t index = 0; index < lists.members->count; index++) {
        const people_person *row = &lists.members->rows[index];
        people_person_sealed event = people_book_bench_sealing(row->person, address_of(row->address), NEXT_KEY);
        people_bench_text text = people_book_bench_text(address_of(row->address));
        if (row->digest_key != NEXT_KEY) return people_book_bench_seal_with(&event, &text);
    }
    for (uint32_t index = 0; index < lists.invites->count; index++) {
        const people_invite *row = &lists.invites->rows[index];
        people_invite_sealed event = people_book_bench_sealing_invite(row->invite, address_of(row->address), NEXT_KEY);
        people_bench_text text = people_book_bench_text(address_of(row->address));
        if (row->digest_key != NEXT_KEY) return people_book_bench_seal_invite_with(&event, &text);
    }
    return lists.owners->digest_key != NEXT_KEY && people_book_bench_owners(anna_and_ben, 2, NEXT_KEY);
}

static uint32_t change_all(uint32_t most) {
    uint32_t changed = 0;
    while (changed < most && change_one()) changed++;
    return changed;
}

static uint32_t person_with(uint32_t address) {
    uint32_t found = 0;
    for (uint16_t number = PEOPLE_BENCH_KEY; number <= NEXT_KEY; number++) {
        uint8_t digest[PEOPLE_DIGEST_BYTES];
        const people_person *row;
        people_book_bench_digest(address, number, digest);
        row = people_person_at(people_book_bench_lists().members, (people_address){digest, number});
        if (row != NULL) found = found * 10u + row->person;
    }
    return found;
}

static void expect_everybody(ctest_t *test) {
    people_lists lists = people_book_bench_lists();
    CHECK_EQ_U64(test, lists.members->count, 3);
    CHECK_EQ_U64(test, lists.invites->count, 2);
    CHECK(test, person_with(ANNA) == ANNA && person_with(BEN) == BEN && person_with(CARL) == CARL && person_with(DORA) == 0u);
    CHECK(test, people_book_bench_is_owner(ANNA) && people_book_bench_is_owner(BEN) && !people_book_bench_is_owner(CARL));
    CHECK(test, people_in_team(&lists, CARL, 7) && !people_in_team(&lists, CARL, 8));
}

static void t_a_crash_in_the_middle_of_a_key_change(ctest_t *test) {
    CHECK(test, open_before_the_change());
    CHECK_EQ_U64(test, change_all(UINT32_MAX), CHANGES);
    take_copy(&whole);
    for (uint32_t stop = 0; stop <= CHANGES; stop++) {
        CHECK(test, open_before_the_change());
        CHECK_EQ_U64(test, change_all(stop), stop);
        expect_everybody(test);
        CHECK(test, people_book_bench_start(2));
        expect_everybody(test);
        CHECK_EQ_U64(test, change_all(UINT32_MAX), CHANGES - stop);
        expect_everybody(test);
        take_copy(&live);
        CHECK(test, memcmp(&live, &whole, sizeof live) == 0);
    }
}

static void t_after_the_change_every_row_has_the_new_number(ctest_t *test) {
    people_lists lists = people_book_bench_lists();
    CHECK(test, open_before_the_change() && change_all(UINT32_MAX) == CHANGES);
    for (uint32_t index = 0; index < lists.members->count; index++) CHECK_EQ_U64(test, lists.members->rows[index].digest_key, NEXT_KEY);
    for (uint32_t index = 0; index < lists.invites->count; index++) CHECK_EQ_U64(test, lists.invites->rows[index].digest_key, NEXT_KEY);
    CHECK_EQ_I64(test, lists.invites->rows[0].until_us, people_bench_t0 + people_bench_week_us);
    CHECK_EQ_U64(test, lists.invites->rows[0].code_digest[0], 0x77);
}

static void t_a_list_with_a_new_number_judges_no_old_row(ctest_t *test) {
    static const uint32_t nobody[] = {EVA};
    CHECK(test, open_before_the_change() && people_book_bench_owners(nobody, 1, NEXT_KEY));
    CHECK(test, people_book_bench_is_owner(ANNA) && people_book_bench_is_owner(BEN));
    CHECK(test, change_one() && people_book_bench_owners(nobody, 1, NEXT_KEY));
    CHECK(test, !people_book_bench_is_owner(ANNA) && people_book_bench_is_owner(BEN));
}

static void t_a_question_from_before_the_change_makes_no_owner(ctest_t *test) {
    static const uint32_t three[] = {ANNA, BEN, CARL};
    people_bench_wish wish = {.kind = ACTS_NEW_OWNER, .whose = CARL, .agreer = ANNA};
    acts_accepted yes;
    CHECK(test, open_before_the_change());
    yes = people_book_bench_yes(&wish);
    CHECK(test, change_all(UINT32_MAX) == CHANGES && people_book_bench_owners(three, 3, NEXT_KEY));
    CHECK(test, people_book_bench_accept(&yes) && people_book_bench_tick() && !people_book_bench_is_owner(CARL));
    CHECK_EQ_U64(test, people_book_bench_agree(&wish), ACTS_DONE);
}

CTEST_SUITE("people_book_rekey", {"a_crash_in_the_middle_of_a_key_change", t_a_crash_in_the_middle_of_a_key_change},
            {"after_the_change_every_row_has_the_new_number", t_after_the_change_every_row_has_the_new_number},
            {"a_list_with_a_new_number_judges_no_old_row", t_a_list_with_a_new_number_judges_no_old_row},
            {"a_question_from_before_the_change_makes_no_owner", t_a_question_from_before_the_change_makes_no_owner})
