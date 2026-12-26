#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/caller/catalog/caller_checks.h"
#include "lib/mod/members/people_book/tests/people_book_bench.h"

enum { ANNA = PEOPLE_BENCH_ANNA, BEN = 2, CARL = 3, NEXT_KEY = PEOPLE_BENCH_KEY + 1, WAITING = 77 };

typedef struct told {
    caller_known_sealed event;
    char name[PEOPLE_BENCH_TEXT];
} told;

static bool known_at(uint32_t which, caller_known_sealed *known) {
    return people_book_bench_said(PEOPLE_BENCH_KNOWN, which, known, sizeof *known) && caller_known_sealed_sound(known);
}

static void t_an_answer_says_who_it_is(ctest_t *test) {
    people_bench_text text = people_book_bench_text(ANNA);
    caller_known_sealed known;
    told whole;
    CHECK(test, people_book_bench_open_with_anna());
    CHECK(test, people_book_bench_bring(BEN, BEN));
    CHECK(test, people_book_bench_ask(ANNA, PEOPLE_BENCH_KEY));
    CHECK(test, known_at(0, &known));
    CHECK_EQ_U64(test, known.person, ANNA);
    CHECK_EQ_U64(test, known.is_owner, CALLER_IS_OWNER);
    CHECK(test, known.conn == (1ull << CALLER_START_PLACE) + 1u);
    CHECK_EQ_U64(test, known.address_bytes, 0);
    CHECK_EQ_U64(test, known.name_bytes, PEOPLE_BENCH_TEXT);
    CHECK_EQ_U64(test, known.waiting, 0);
    CHECK(test, people_book_bench_said(PEOPLE_BENCH_KNOWN, 0, &whole, sizeof whole));
    CHECK(test, memcmp(whole.name, text.name, sizeof text.name) == 0);
    CHECK(test, people_book_bench_ask(BEN, PEOPLE_BENCH_KEY));
    CHECK(test, known_at(0, &known));
    CHECK_EQ_U64(test, known.person, BEN);
    CHECK_EQ_U64(test, known.is_owner, CALLER_IS_NO_OWNER);
}

static void t_each_reason_has_its_number(ctest_t *test) {
    CHECK(test, people_book_bench_open(false));
    CHECK_EQ_U64(test, people_book_bench_answer(ANNA, PEOPLE_BENCH_KEY), CALLER_NOT_COMPARED);
    CHECK(test, people_book_bench_one_owner(ANNA));
    CHECK_EQ_U64(test, people_book_bench_answer(ANNA, PEOPLE_BENCH_KEY), CALLER_NO_OWNER_YET);
    CHECK_EQ_U64(test, people_book_bench_answer(BEN, PEOPLE_BENCH_KEY), CALLER_NOT_ADDED);
    CHECK_EQ_U64(test, people_book_bench_answer(ANNA, NEXT_KEY), CALLER_NOT_COMPARED);
    CHECK(test, people_book_bench_open_with_anna() && people_book_bench_invite(1, BEN));
    CHECK_EQ_U64(test, people_book_bench_answer(BEN, PEOPLE_BENCH_KEY), CALLER_INVITED);
    people_book_bench_at(people_bench_t0 + people_bench_week_us);
    CHECK_EQ_U64(test, people_book_bench_answer(BEN, PEOPLE_BENCH_KEY), CALLER_NOT_ADDED);
}

static void t_the_first_reason_that_fits_counts(ctest_t *test) {
    static const uint32_t both[] = {ANNA, BEN};
    people_invite_sealed event = people_book_bench_sealing_invite(1, BEN, NEXT_KEY);
    people_bench_text text = people_book_bench_text(BEN);
    CHECK(test, people_book_bench_open_with_anna() && people_book_bench_invite(1, BEN) && people_book_bench_invite(2, CARL));
    CHECK(test, people_book_bench_owners(both, 2, PEOPLE_BENCH_KEY));
    CHECK_EQ_U64(test, people_book_bench_answer(BEN, PEOPLE_BENCH_KEY), CALLER_INVITED);
    CHECK(test, people_book_bench_seal_invite_with(&event, &text));
    CHECK_EQ_U64(test, people_book_bench_answer(CARL, PEOPLE_BENCH_KEY), CALLER_INVITED);
    CHECK_EQ_U64(test, people_book_bench_answer(BEN, PEOPLE_BENCH_KEY), CALLER_NOT_COMPARED);
    CHECK(test, people_book_bench_owners(&both[1], 1, PEOPLE_BENCH_KEY));
    CHECK_EQ_U64(test, people_book_bench_answer(BEN, PEOPLE_BENCH_KEY), CALLER_NO_OWNER_YET);
}

static void t_a_waiting_key_is_free_after_the_answer(ctest_t *test) {
    caller_ask_sealed ask = {.conn = (1ull << CALLER_START_PLACE) + 5u, .waiting = WAITING, .digest_key = PEOPLE_BENCH_KEY,
                             .address_bytes = PEOPLE_BENCH_TEXT, .seal_version = 1, .key_sort = CALLER_KEY_OF_WAITING, .caller = CALLER_IS_PERSON};
    static _Alignas(8) unsigned char record[sizeof ask + PEOPLE_BENCH_TEXT];
    caller_refused_sealed refused;
    caller_known_sealed known;
    people_book_bench_digest(ANNA, PEOPLE_BENCH_KEY, ask.address_digest);
    memcpy(record, &ask, sizeof ask);
    CHECK(test, people_book_bench_open_with_anna());
    CHECK(test, people_book_bench_step(PEOPLE_BENCH_ASK, record, sizeof record));
    CHECK(test, known_at(0, &known));
    CHECK_EQ_U64(test, known.waiting_free, WAITING);
    CHECK_EQ_U64(test, known.conn, ask.conn);
    people_book_bench_digest(BEN, PEOPLE_BENCH_KEY, ask.address_digest);
    memcpy(record, &ask, sizeof ask);
    CHECK(test, people_book_bench_step(PEOPLE_BENCH_ASK, record, sizeof record));
    CHECK(test, people_book_bench_said(PEOPLE_BENCH_REFUSED, 0, &refused, sizeof refused));
    CHECK_EQ_U64(test, refused.waiting_free, WAITING);
    CHECK_EQ_U64(test, refused.conn, ask.conn);
    CHECK(test, memcmp(refused.address_digest, ask.address_digest, PEOPLE_DIGEST_BYTES) == 0);
}

static void t_a_question_that_is_not_sound_opens_nothing(ctest_t *test) {
    caller_ask_sealed ask = {.conn = (1ull << CALLER_START_PLACE) + 5u, .digest_key = PEOPLE_BENCH_KEY,
                             .key_sort = CALLER_KEY_OF_WAITING, .caller = CALLER_IS_CLAIMED};
    caller_refused_sealed refused;
    people_book_bench_digest(ANNA, PEOPLE_BENCH_KEY, ask.address_digest);
    CHECK(test, people_book_bench_open_with_anna() && people_book_bench_step(PEOPLE_BENCH_ASK, &ask, sizeof ask));
    CHECK_EQ_U64(test, people_book_bench_count(PEOPLE_BENCH_KNOWN), 0);
    CHECK(test, people_book_bench_said(PEOPLE_BENCH_REFUSED, 0, &refused, sizeof refused) && refused.reason == CALLER_BAD_EMAIL);
    ask.conn = 1ull << CALLER_START_PLACE;
    CHECK(test, people_book_bench_step(PEOPLE_BENCH_ASK, &ask, sizeof ask));
    CHECK(test, people_book_bench_count(PEOPLE_BENCH_KNOWN) == 0u && people_book_bench_count(PEOPLE_BENCH_REFUSED) == 0u);
}

static bool start_again_with_ben(void) {
    return people_book_bench_open_with_anna() && people_book_bench_bring(BEN, BEN) && people_book_bench_start(2);
}

static void t_news_after_a_start_come_after_the_owners(ctest_t *test) {
    people_person_sealed event = people_book_bench_sealing(BEN, BEN, PEOPLE_BENCH_KEY);
    people_bench_text text = people_book_bench_text(BEN);
    caller_known_sealed known;
    CHECK(test, start_again_with_ben());
    CHECK_EQ_U64(test, people_book_bench_count(PEOPLE_BENCH_KNOWN), 0);
    CHECK(test, people_book_bench_tick());
    CHECK_EQ_U64(test, people_book_bench_count(PEOPLE_BENCH_KNOWN), 0);
    CHECK(test, people_book_bench_seal_with(&event, &text));
    CHECK_EQ_U64(test, people_book_bench_count(PEOPLE_BENCH_KNOWN), 0);
    CHECK(test, people_book_bench_one_owner(CARL));
    CHECK_EQ_U64(test, people_book_bench_count(PEOPLE_BENCH_KNOWN), 2);
    CHECK(test, known_at(0, &known));
    CHECK_EQ_U64(test, known.person, ANNA);
    CHECK_EQ_U64(test, known.is_owner, CALLER_IS_NO_OWNER);
    CHECK_EQ_U64(test, known.conn, 2ull << CALLER_START_PLACE);
    CHECK(test, known_at(1, &known));
    CHECK_EQ_U64(test, known.person, BEN);
}

static void t_before_the_owners_nobody_is_called_an_owner(ctest_t *test) {
    caller_known_sealed known;
    CHECK(test, start_again_with_ben());
    CHECK(test, people_book_bench_ask(ANNA, PEOPLE_BENCH_KEY));
    CHECK(test, known_at(0, &known));
    CHECK_EQ_U64(test, known.is_owner, CALLER_OWNER_NOT_KNOWN);
}

static bool open_with_people(uint32_t count) {
    bool holds = people_book_bench_open_with_anna();
    for (uint32_t person = BEN; holds && person <= count; person++) holds = people_book_bench_bring(person, person);
    return holds;
}

static void count_told(uint32_t times[PEOPLE_MOST + 1]) {
    caller_known_sealed known;
    for (uint32_t which = 0; known_at(which, &known); which++) times[known.person <= PEOPLE_MOST ? known.person : 0]++;
}

static void t_all_128_people_are_told_once(ctest_t *test) {
    static uint32_t times[PEOPLE_MOST + 1];
    CHECK(test, open_with_people(PEOPLE_MOST));
    CHECK(test, people_book_bench_start(2));
    CHECK(test, people_book_bench_one_owner(ANNA));
    for (uint32_t round = 0; round < 4; round++) {
        count_told(times);
        CHECK(test, people_book_bench_tick());
    }
    for (uint32_t person = ANNA; person <= PEOPLE_MOST; person++) CHECK_EQ_U64(test, times[person], 1);
    CHECK_EQ_U64(test, times[0], 0);
}

static void t_who_changes_while_the_others_are_told_is_told_later(ctest_t *test) {
    people_person_sealed event = people_book_bench_sealing(100, 100, PEOPLE_BENCH_KEY);
    people_bench_text text = people_book_bench_text(100);
    CHECK(test, open_with_people(100));
    CHECK(test, people_book_bench_start(2));
    CHECK(test, people_book_bench_one_owner(ANNA));
    CHECK_EQ_U64(test, people_book_bench_run()->told, EV_MAX_MOST);
    CHECK(test, people_book_bench_seal_with(&event, &text));
    CHECK_EQ_U64(test, people_book_bench_count(PEOPLE_BENCH_KNOWN), 0);
    CHECK(test, people_book_bench_bring(101, 101));
    CHECK_EQ_U64(test, people_book_bench_run()->told, EV_MAX_MOST);
    CHECK(test, people_book_bench_tick());
    CHECK_EQ_U64(test, people_book_bench_count(PEOPLE_BENCH_KNOWN), 101u - EV_MAX_MOST);
}

static void t_a_new_list_of_owners_tells_everybody_again(ctest_t *test) {
    caller_known_sealed known;
    CHECK(test, people_book_bench_open_with_anna() && people_book_bench_bring(BEN, BEN));
    CHECK(test, people_book_bench_one_owner(BEN));
    CHECK_EQ_U64(test, people_book_bench_count(PEOPLE_BENCH_KNOWN), 2);
    CHECK(test, known_at(0, &known) && known.person == ANNA && known.is_owner == CALLER_IS_NO_OWNER);
}

static void t_each_change_of_a_person_is_told(ctest_t *test) {
    people_person_sealed event = people_book_bench_sealing(BEN, CARL, PEOPLE_BENCH_KEY);
    people_bench_text text = people_book_bench_text(CARL);
    caller_known_sealed known;
    caller_gone gone;
    CHECK(test, people_book_bench_open_with_anna());
    CHECK(test, people_book_bench_bring(BEN, BEN));
    CHECK(test, known_at(0, &known));
    CHECK_EQ_U64(test, known.person, BEN);
    CHECK_EQ_U64(test, known.is_owner, CALLER_IS_NO_OWNER);
    event.why = PEOPLE_NEW_TEXT;
    event.by_person = BEN;
    CHECK(test, people_book_bench_seal_with(&event, &text));
    CHECK(test, known_at(0, &known));
    CHECK_EQ_U64(test, known.seal_version, 2);
    CHECK(test, memcmp(known.address_digest, event.address_digest, PEOPLE_DIGEST_BYTES) == 0);
    CHECK_EQ_U64(test, known.is_owner, CALLER_IS_NO_OWNER);
    CHECK(test, people_book_bench_remove(BEN, ANNA, PEOPLE_TAKEN_OUT));
    CHECK(test, people_book_bench_said(PEOPLE_BENCH_GONE, 0, &gone, sizeof gone));
    CHECK_EQ_U64(test, gone.person, BEN);
}

static void t_a_new_owner_is_told(ctest_t *test) {
    static const uint32_t both[] = {ANNA, BEN};
    people_bench_wish wish = {.kind = ACTS_NEW_OWNER, .whose = BEN, .agreer = ANNA};
    caller_known_sealed known;
    acts_accepted yes;
    CHECK(test, people_book_bench_open_with_anna() && people_book_bench_bring(BEN, BEN));
    CHECK(test, people_book_bench_owners(both, 2, PEOPLE_BENCH_KEY));
    yes = people_book_bench_yes(&wish);
    CHECK(test, people_book_bench_accept(&yes) && people_book_bench_tick());
    CHECK(test, known_at(0, &known));
    CHECK_EQ_U64(test, known.person, BEN);
    CHECK_EQ_U64(test, known.is_owner, CALLER_IS_OWNER);
}

static void t_a_plain_name_is_never_told(ctest_t *test) {
    people_person_added event = people_book_bench_adding(ANNA, ANNA, 0);
    people_bench_text text = people_book_bench_text(ANNA);
    caller_known_sealed known;
    event.held = PEOPLE_PLAIN;
    CHECK(test, people_book_bench_open(false));
    CHECK(test, people_book_bench_one_owner(ANNA));
    CHECK(test, people_book_bench_add_with(&event, &text));
    CHECK(test, known_at(0, &known));
    CHECK_EQ_U64(test, known.person, ANNA);
    CHECK_EQ_U64(test, known.name_bytes, 0);
    CHECK_EQ_U64(test, known.seal_version, 0);
    CHECK(test, people_book_bench_ask(ANNA, PEOPLE_BENCH_KEY));
    CHECK(test, known_at(0, &known));
    CHECK_EQ_U64(test, known.name_bytes, 0);
}

CTEST_SUITE("people_book_news", {"an_answer_says_who_it_is", t_an_answer_says_who_it_is},
            {"each_reason_has_its_number", t_each_reason_has_its_number},
            {"the_first_reason_that_fits_counts", t_the_first_reason_that_fits_counts},
            {"a_waiting_key_is_free_after_the_answer", t_a_waiting_key_is_free_after_the_answer},
            {"a_question_that_is_not_sound_opens_nothing", t_a_question_that_is_not_sound_opens_nothing},
            {"news_after_a_start_come_after_the_owners", t_news_after_a_start_come_after_the_owners},
            {"before_the_owners_nobody_is_called_an_owner", t_before_the_owners_nobody_is_called_an_owner},
            {"all_128_people_are_told_once", t_all_128_people_are_told_once},
            {"who_changes_while_the_others_are_told_is_told_later", t_who_changes_while_the_others_are_told_is_told_later},
            {"a_new_list_of_owners_tells_everybody_again", t_a_new_list_of_owners_tells_everybody_again},
            {"each_change_of_a_person_is_told", t_each_change_of_a_person_is_told},
            {"a_new_owner_is_told", t_a_new_owner_is_told},
            {"a_plain_name_is_never_told", t_a_plain_name_is_never_told})
