#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/members/people_book/tests/people_book_bench.h"

enum { ANNA = PEOPLE_BENCH_ANNA, BEN = 2, CARL = 3, DORA = 4, NEXT_KEY = PEOPLE_BENCH_KEY + 1, OLDER_KEY = PEOPLE_BENCH_KEY - 1 };

static people_book_state before;
static people_book_state after;

static const people_person *row_of(uint32_t person) {
    return people_person_of(people_book_bench_lists().members, person);
}

static bool open_with_ben(void) {
    return people_book_bench_open_with_anna() && people_book_bench_bring(BEN, BEN);
}

static bool seal(const people_person_sealed *event, uint32_t address) {
    people_bench_text text = people_book_bench_text(address);
    return people_book_bench_seal_with(event, &text);
}

static bool seal_changes_nothing(const people_person_sealed *event, uint32_t address) {
    people_book_bench_copy(&before);
    if (!seal(event, address)) return false;
    people_book_bench_copy(&after);
    return memcmp(&before, &after, sizeof before) == 0;
}

static bool open_full(void) {
    bool holds = people_book_bench_open_with_anna();
    for (uint32_t person = BEN; holds && person <= PEOPLE_MOST; person++) holds = people_book_bench_bring(person, person);
    return holds;
}

static void t_the_129th_person_is_refused_and_nobody_is_pushed_out(ctest_t *test) {
    CHECK(test, open_full());
    CHECK_EQ_U64(test, people_book_bench_lists().members->count, PEOPLE_MOST);
    CHECK(test, people_book_bench_invite(200, PEOPLE_MOST + 1));
    CHECK(test, people_book_bench_add(PEOPLE_MOST + 1, PEOPLE_MOST + 1, 200));
    CHECK(test, !people_book_bench_is_here(PEOPLE_MOST + 1));
    CHECK_EQ_U64(test, people_book_bench_count(PEOPLE_BENCH_INVITE_ENDED), 0);
    for (uint32_t person = ANNA; person <= PEOPLE_MOST; person++) CHECK(test, people_book_bench_is_here(person));
    CHECK(test, people_book_bench_remove(BEN, ANNA, PEOPLE_TAKEN_OUT));
    CHECK(test, people_book_bench_add(PEOPLE_MOST + 2, PEOPLE_MOST + 1, 200));
    CHECK(test, people_book_bench_is_here(PEOPLE_MOST + 2));
}

static void t_a_number_is_never_given_twice(ctest_t *test) {
    CHECK(test, open_with_ben() && people_book_bench_remove(BEN, ANNA, PEOPLE_TAKEN_OUT));
    CHECK(test, people_book_bench_invite(5, CARL));
    CHECK(test, people_book_bench_add(BEN, CARL, 5) && !people_book_bench_is_here(BEN));
    CHECK(test, people_book_bench_add(ANNA, CARL, 5) && people_book_bench_is_owner(ANNA));
    CHECK(test, people_book_bench_add(CARL, CARL, 5) && people_book_bench_is_here(CARL));
}

static void t_one_address_is_one_person(ctest_t *test) {
    CHECK(test, open_with_ben() && people_book_bench_invite(5, BEN));
    CHECK(test, people_book_bench_add(CARL, BEN, 5) && !people_book_bench_is_here(CARL) && people_book_bench_is_here(BEN));
}

static void t_an_address_with_another_key_number_is_not_the_same(ctest_t *test) {
    people_person_added event = people_book_bench_adding(BEN, BEN, 1);
    people_bench_text text = people_book_bench_text(BEN);
    event.digest_key = NEXT_KEY;
    CHECK(test, people_book_bench_open_with_anna());
    CHECK(test, people_book_bench_invite(1, BEN));
    CHECK(test, people_book_bench_add_with(&event, &text));
    CHECK(test, !people_book_bench_is_here(BEN));
    CHECK(test, people_book_bench_add(CARL, BEN, 1));
    CHECK(test, people_book_bench_is_here(CARL));
    CHECK_EQ_U64(test, people_book_bench_answer(ANNA, NEXT_KEY), CALLER_NOT_COMPARED);
}

static void t_the_list_knows_an_address_only_by_its_key_number(ctest_t *test) {
    people_person_added event = people_book_bench_adding(ANNA, ANNA, 0);
    people_bench_text text = people_book_bench_text(ANNA);
    CHECK(test, people_book_bench_open(false));
    CHECK(test, people_book_bench_one_owner(ANNA));
    event.digest_key = NEXT_KEY;
    CHECK(test, people_book_bench_add_with(&event, &text));
    CHECK(test, !people_book_bench_is_here(ANNA));
}

static void t_a_digest_of_zeros_is_nobody(ctest_t *test) {
    people_person_added event = people_book_bench_adding(ANNA, ANNA, 0);
    people_invite_made made = people_book_bench_inviting(1, BEN);
    people_bench_text text = people_book_bench_text(ANNA);
    static const uint32_t none[] = {0};
    memset(event.address_digest, 0, sizeof event.address_digest);
    memset(made.address_digest, 0, sizeof made.address_digest);
    CHECK(test, people_book_bench_open(false) && people_book_bench_owners(none, 1, PEOPLE_BENCH_KEY));
    CHECK(test, people_book_bench_add_with(&event, &text) && !people_book_bench_is_here(ANNA));
    CHECK(test, people_book_bench_open_with_anna() && people_book_bench_invite_with(&made, &text));
    CHECK_EQ_U64(test, people_book_bench_lists().invites->count, 0);
}

static void t_sealed_bytes_are_kept_as_they_are(ctest_t *test) {
    people_bench_text text = people_book_bench_text(BEN);
    people_person_sealed event = people_book_bench_sealing(BEN, BEN, NEXT_KEY);
    CHECK(test, open_with_ben());
    CHECK(test, memcmp(row_of(BEN)->address, text.address, sizeof text.address) == 0);
    CHECK(test, memcmp(row_of(BEN)->name, text.name, sizeof text.name) == 0);
    CHECK_EQ_U64(test, row_of(BEN)->address_bytes, PEOPLE_BENCH_TEXT);
    CHECK_EQ_U64(test, row_of(BEN)->name_bytes, PEOPLE_BENCH_TEXT);
    event.address_bytes = PEOPLE_BENCH_TEXT * 2;
    event.name_bytes = 0;
    CHECK(test, seal(&event, CARL));
    text = people_book_bench_text(CARL);
    CHECK(test, memcmp(row_of(BEN)->address, &text, sizeof text) == 0);
    CHECK_EQ_U64(test, row_of(BEN)->name[0], 0);
    CHECK_EQ_U64(test, row_of(BEN)->digest_key, NEXT_KEY);
    CHECK_EQ_U64(test, row_of(BEN)->seal_version, 2);
    CHECK_EQ_U64(test, row_of(BEN)->name_bytes, 0);
}

static void t_a_changed_address_needs_somebody_who_changed_it(ctest_t *test) {
    people_person_sealed event = people_book_bench_sealing(BEN, DORA, PEOPLE_BENCH_KEY);
    CHECK(test, open_with_ben());
    CHECK(test, people_book_bench_bring(CARL, CARL));
    event.why = PEOPLE_NEW_TEXT;
    CHECK(test, seal_changes_nothing(&event, DORA));
    event.by_person = CARL;
    CHECK(test, seal_changes_nothing(&event, DORA));
    event.by_person = BEN;
    event.why = PEOPLE_NEW_DIGEST_KEY;
    CHECK(test, seal_changes_nothing(&event, DORA));
    event.why = PEOPLE_NEW_KEY_VERSION;
    CHECK(test, seal_changes_nothing(&event, DORA));
    event.why = PEOPLE_NEW_TEXT;
    CHECK(test, seal(&event, DORA));
    CHECK_EQ_U64(test, people_book_bench_answer(BEN, PEOPLE_BENCH_KEY), CALLER_NOT_ADDED);
    event.by_person = ANNA;
    people_book_bench_digest(BEN, PEOPLE_BENCH_KEY, event.address_digest);
    CHECK(test, seal(&event, BEN));
    CHECK_EQ_U64(test, people_book_bench_answer(DORA, PEOPLE_BENCH_KEY), CALLER_NOT_ADDED);
}

static void t_a_new_version_of_a_key_changes_the_bytes_only(ctest_t *test) {
    people_person_sealed event = people_book_bench_sealing(BEN, BEN, PEOPLE_BENCH_KEY);
    event.why = PEOPLE_NEW_KEY_VERSION;
    CHECK(test, open_with_ben() && seal(&event, DORA) && row_of(BEN)->seal_version == 2u);
    event.digest_key = NEXT_KEY;
    CHECK(test, seal_changes_nothing(&event, DORA));
    event = people_book_bench_sealing(BEN, BEN, OLDER_KEY);
    CHECK(test, seal_changes_nothing(&event, DORA));
}

static void t_no_change_makes_two_people_of_one_address(ctest_t *test) {
    people_person_sealed event = people_book_bench_sealing(BEN, ANNA, PEOPLE_BENCH_KEY);
    event.why = PEOPLE_NEW_TEXT;
    event.by_person = BEN;
    CHECK(test, open_with_ben() && seal_changes_nothing(&event, ANNA));
    memset(event.address_digest, 0, sizeof event.address_digest);
    CHECK(test, seal_changes_nothing(&event, ANNA));
}

static void t_a_change_never_says_who_is_an_owner(ctest_t *test) {
    people_person_sealed event = people_book_bench_sealing(ANNA, DORA, PEOPLE_BENCH_KEY);
    event.why = PEOPLE_NEW_TEXT;
    event.by_person = ANNA;
    CHECK(test, open_with_ben() && seal(&event, DORA) && people_book_bench_is_owner(ANNA));
    event = people_book_bench_sealing(BEN, ANNA, PEOPLE_BENCH_KEY);
    event.why = PEOPLE_NEW_TEXT;
    event.by_person = BEN;
    CHECK(test, seal(&event, ANNA) && !people_book_bench_is_owner(BEN));
    CHECK(test, people_book_bench_one_owner(ANNA) && !people_book_bench_is_owner(BEN) && !people_book_bench_is_owner(ANNA));
}

static void t_nothing_changes_for_somebody_who_is_gone(ctest_t *test) {
    people_person_sealed event = people_book_bench_sealing(BEN, BEN, NEXT_KEY);
    people_invite_sealed invite = people_book_bench_sealing_invite(1, BEN, NEXT_KEY);
    people_bench_text text = people_book_bench_text(BEN);
    CHECK(test, open_with_ben() && people_book_bench_remove(BEN, ANNA, PEOPLE_ERASED));
    CHECK(test, seal_changes_nothing(&event, BEN));
    CHECK(test, people_book_bench_seal_invite_with(&invite, &text));
    people_book_bench_copy(&after);
    CHECK(test, memcmp(&before, &after, sizeof before) == 0 && people_book_bench_remove(BEN, ANNA, PEOPLE_ERASED));
    CHECK_EQ_U64(test, people_book_bench_count(PEOPLE_BENCH_GONE), 0);
}

static uint32_t version_after(const people_invite_sealed *event) {
    people_bench_text text = people_book_bench_text(DORA);
    return people_book_bench_seal_invite_with(event, &text) ? people_book_bench_lists().invites->rows[0].seal_version : 0u;
}

static void t_an_invitation_changes_by_the_same_rules(ctest_t *test) {
    people_invite_sealed event = people_book_bench_sealing_invite(1, DORA, PEOPLE_BENCH_KEY);
    CHECK(test, people_book_bench_open_with_anna());
    CHECK(test, people_book_bench_invite(1, BEN));
    CHECK(test, people_book_bench_invite(2, CARL));
    CHECK_EQ_U64(test, version_after(&event), 1);
    event.why = PEOPLE_NEW_TEXT;
    CHECK_EQ_U64(test, version_after(&event), 1);
    event.by_person = ANNA;
    people_book_bench_digest(CARL, PEOPLE_BENCH_KEY, event.address_digest);
    CHECK_EQ_U64(test, version_after(&event), 1);
    people_book_bench_digest(DORA, PEOPLE_BENCH_KEY, event.address_digest);
    CHECK_EQ_U64(test, version_after(&event), 2);
    CHECK(test, people_book_bench_add(BEN, BEN, 1));
    CHECK(test, !people_book_bench_is_here(BEN));
    CHECK(test, people_book_bench_add(CARL, DORA, 1));
    CHECK(test, people_book_bench_is_here(CARL));
}

static void t_nothing_of_a_person_stays_after_the_end(ctest_t *test) {
    static const uint32_t both[] = {ANNA, BEN};
    uint8_t digest[PEOPLE_DIGEST_BYTES];
    people_bench_text text = people_book_bench_text(BEN);
    people_bench_wish wish = {.kind = ACTS_NEW_OWNER, .whose = BEN, .agreer = ANNA};
    acts_accepted yes;
    CHECK(test, open_with_ben() && people_book_bench_owners(both, 2, PEOPLE_BENCH_KEY));
    yes = people_book_bench_yes(&wish);
    CHECK(test, people_book_bench_accept(&yes) && people_book_bench_remove(BEN, ANNA, PEOPLE_ERASED));
    CHECK(test, people_book_bench_one_owner(ANNA));
    people_book_bench_digest(BEN, PEOPLE_BENCH_KEY, digest);
    people_book_bench_copy(&after);
    for (size_t place = 0; place + sizeof text.name <= sizeof after; place += 2) {
        const unsigned char *bytes = (const unsigned char *)&after + place;
        CHECK(test, memcmp(bytes, digest, sizeof digest) != 0 && memcmp(bytes, text.address, sizeof text.address) != 0);
        CHECK(test, memcmp(bytes, text.name, sizeof text.name) != 0);
    }
}

CTEST_SUITE("people_book_people", {"the_129th_person_is_refused_and_nobody_is_pushed_out", t_the_129th_person_is_refused_and_nobody_is_pushed_out},
            {"a_number_is_never_given_twice", t_a_number_is_never_given_twice},
            {"one_address_is_one_person", t_one_address_is_one_person},
            {"an_address_with_another_key_number_is_not_the_same", t_an_address_with_another_key_number_is_not_the_same},
            {"the_list_knows_an_address_only_by_its_key_number", t_the_list_knows_an_address_only_by_its_key_number},
            {"a_digest_of_zeros_is_nobody", t_a_digest_of_zeros_is_nobody},
            {"sealed_bytes_are_kept_as_they_are", t_sealed_bytes_are_kept_as_they_are},
            {"a_changed_address_needs_somebody_who_changed_it", t_a_changed_address_needs_somebody_who_changed_it},
            {"a_new_version_of_a_key_changes_the_bytes_only", t_a_new_version_of_a_key_changes_the_bytes_only},
            {"no_change_makes_two_people_of_one_address", t_no_change_makes_two_people_of_one_address},
            {"a_change_never_says_who_is_an_owner", t_a_change_never_says_who_is_an_owner},
            {"nothing_changes_for_somebody_who_is_gone", t_nothing_changes_for_somebody_who_is_gone},
            {"an_invitation_changes_by_the_same_rules", t_an_invitation_changes_by_the_same_rules},
            {"nothing_of_a_person_stays_after_the_end", t_nothing_of_a_person_stays_after_the_end})
