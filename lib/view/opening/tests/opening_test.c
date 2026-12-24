#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/opening/opening.h"

static opening_key guest_key(uint32_t person, uint16_t read, const char *thing) {
    return (opening_key){person, read, core_str_from_cstr(thing)};
}

static void t_a_stored_opening_is_taken_once(ctest_t *test) {
    static opening_slot slots[OPENING_SLOTS];
    opening_key key = guest_key(4, 2, "12/2");
    CHECK_EQ_U64(test, opening_ask(slots, &key, 7, 100), 7);
    CHECK_EQ_U64(test, opening_take(slots, &key, 101), OPENING_ASKED);
    opening_answered(slots, 7, true, 102);
    CHECK_EQ_U64(test, opening_take(slots, &key, 103), OPENING_STORED);
    CHECK_EQ_U64(test, opening_take(slots, &key, 103), OPENING_NONE);
}

static void t_a_refused_opening_is_taken_once(ctest_t *test) {
    static opening_slot slots[OPENING_SLOTS];
    opening_key key = guest_key(4, 2, "12");
    CHECK_EQ_U64(test, opening_ask(slots, &key, 7, 100), 7);
    opening_answered(slots, 7, false, 101);
    CHECK_EQ_U64(test, opening_take(slots, &key, 101), OPENING_REFUSED);
    CHECK_EQ_U64(test, opening_take(slots, &key, 101), OPENING_NONE);
}

static void t_another_person_read_or_thing_gets_nothing(ctest_t *test) {
    static opening_slot slots[OPENING_SLOTS];
    opening_key key = guest_key(4, 2, "12");
    opening_key others[] = {guest_key(5, 2, "12"), guest_key(4, 3, "12"), guest_key(4, 2, "13"), guest_key(4, 2, "1"),
                            guest_key(4, 2, "12/2")};
    CHECK_EQ_U64(test, opening_ask(slots, &key, 7, 100), 7);
    opening_answered(slots, 7, true, 100);
    for (size_t index = 0; index < 5; index++) CHECK_EQ_U64(test, opening_take(slots, &others[index], 100), OPENING_NONE);
    CHECK_EQ_U64(test, opening_take(slots, &key, 100), OPENING_STORED);
}

static void t_an_answer_for_another_number_is_ignored(ctest_t *test) {
    static opening_slot slots[OPENING_SLOTS];
    opening_key key = guest_key(4, 2, "12");
    CHECK_EQ_U64(test, opening_ask(slots, &key, 7, 100), 7);
    opening_answered(slots, 8, true, 100);
    CHECK_EQ_U64(test, opening_take(slots, &key, 100), OPENING_ASKED);
}

static void t_a_slot_lives_60_seconds(ctest_t *test) {
    static opening_slot slots[OPENING_SLOTS];
    opening_key key = guest_key(4, 2, "12");
    CHECK_EQ_U64(test, opening_ask(slots, &key, 7, 100), 7);
    opening_answered(slots, 7, true, 159);
    CHECK_EQ_U64(test, opening_take(slots, &key, 160), OPENING_NONE);
    CHECK_EQ_U64(test, opening_ask(slots, &key, 8, 200), 8);
    opening_answered(slots, 8, true, 200);
    CHECK_EQ_U64(test, opening_take(slots, &key, 259), OPENING_STORED);
}

static void t_a_late_answer_is_ignored(ctest_t *test) {
    static opening_slot slots[OPENING_SLOTS];
    opening_key key = guest_key(4, 2, "12");
    CHECK_EQ_U64(test, opening_ask(slots, &key, 7, 100), 7);
    opening_answered(slots, 7, true, 160);
    CHECK_EQ_U64(test, opening_take(slots, &key, 160), OPENING_NONE);
}

static void t_a_second_answer_does_not_turn_refused_into_stored(ctest_t *test) {
    static opening_slot slots[OPENING_SLOTS];
    opening_key key = guest_key(4, 2, "12");
    CHECK_EQ_U64(test, opening_ask(slots, &key, 7, 100), 7);
    opening_answered(slots, 7, false, 101);
    opening_answered(slots, 7, true, 102);
    CHECK_EQ_U64(test, opening_take(slots, &key, 103), OPENING_REFUSED);
    CHECK_EQ_U64(test, opening_ask(slots, &key, 8, 110), 8);
    opening_answered(slots, 8, true, 111);
    opening_answered(slots, 8, false, 112);
    CHECK_EQ_U64(test, opening_take(slots, &key, 113), OPENING_STORED);
}

static void t_an_expired_opening_stays_closed_when_the_clock_goes_back(ctest_t *test) {
    static opening_slot slots[OPENING_SLOTS];
    opening_key key = guest_key(4, 2, "12");
    opening_key other = guest_key(5, 2, "12");
    CHECK_EQ_U64(test, opening_ask(slots, &key, 7, 100), 7);
    opening_answered(slots, 7, true, 101);
    CHECK_EQ_U64(test, opening_take(slots, &other, 160), OPENING_NONE);
    CHECK_EQ_U64(test, opening_take(slots, &key, 150), OPENING_NONE);
}

static void t_a_clock_set_back_before_the_ask_closes_the_opening(ctest_t *test) {
    static opening_slot slots[OPENING_SLOTS];
    opening_key key = guest_key(4, 2, "12");
    CHECK_EQ_U64(test, opening_ask(slots, &key, 7, 100), 7);
    opening_answered(slots, 7, true, 100);
    CHECK_EQ_U64(test, opening_take(slots, &key, 99), OPENING_NONE);
    CHECK_EQ_U64(test, opening_take(slots, &key, 101), OPENING_NONE);
}

static void t_a_number_in_use_is_refused(ctest_t *test) {
    static opening_slot slots[OPENING_SLOTS];
    opening_key key = guest_key(4, 2, "12");
    opening_key other = guest_key(5, 2, "12");
    CHECK_EQ_U64(test, opening_ask(slots, &key, 7, 100), 7);
    CHECK_EQ_U64(test, opening_ask(slots, &other, 7, 100), 0);
    CHECK_EQ_U64(test, opening_ask(slots, &key, 7, 100), 0);
    CHECK_EQ_U64(test, opening_take(slots, &other, 100), OPENING_NONE);
    CHECK_EQ_U64(test, opening_ask(slots, &other, 7, 160), 7);
}

static void t_a_second_ask_takes_the_old_slot(ctest_t *test) {
    static opening_slot slots[OPENING_SLOTS];
    opening_key key = guest_key(4, 2, "12");
    CHECK_EQ_U64(test, opening_ask(slots, &key, 7, 100), 7);
    CHECK_EQ_U64(test, opening_ask(slots, &key, 8, 130), 8);
    CHECK_EQ_U64(test, slots[1].state, OPENING_NONE);
    opening_answered(slots, 7, true, 131);
    CHECK_EQ_U64(test, opening_take(slots, &key, 131), OPENING_ASKED);
    opening_answered(slots, 8, true, 131);
    CHECK_EQ_U64(test, opening_take(slots, &key, 189), OPENING_STORED);
}

static void t_sixteen_slots_are_full_at_the_seventeenth_ask(ctest_t *test) {
    static opening_slot slots[OPENING_SLOTS];
    for (uint32_t person = 1; person <= 16; person++) {
        opening_key key = guest_key(person, 1, "a");
        CHECK_EQ_U64(test, opening_ask(slots, &key, person, 100), person);
    }
    opening_key more = guest_key(17, 1, "a");
    opening_key first = guest_key(1, 1, "a");
    CHECK_EQ_U64(test, opening_ask(slots, &more, 17, 159), 0);
    CHECK_EQ_U64(test, opening_ask(slots, &first, 18, 159), 18);
    CHECK_EQ_U64(test, opening_ask(slots, &more, 19, 160), 19);
}

static void t_a_thing_has_1_to_48_bytes_and_a_number_is_not_0(ctest_t *test) {
    static opening_slot slots[OPENING_SLOTS];
    static const char long_thing[] = "0123456789012345678901234567890123456789012345678";
    opening_key most = {4, 2, {long_thing, 48}};
    opening_key over = {4, 2, {long_thing, 49}};
    opening_key none = {4, 2, {long_thing, 0}};
    CHECK_EQ_U64(test, opening_ask(slots, &most, 1, 100), 1);
    CHECK_EQ_U64(test, opening_ask(slots, &over, 2, 100), 0);
    CHECK_EQ_U64(test, opening_ask(slots, &none, 3, 100), 0);
    CHECK_EQ_U64(test, opening_ask(slots, &most, 0, 100), 0);
    CHECK_EQ_U64(test, opening_take(slots, &over, 100), OPENING_NONE);
    CHECK_EQ_U64(test, sizeof(opening_slot), 72);
}

static void t_a_time_too_large_to_add_to_is_refused(ctest_t *test) {
    static opening_slot slots[OPENING_SLOTS];
    opening_key key = guest_key(4, 2, "12");
    CHECK_EQ_U64(test, opening_ask(slots, &key, 1, INT64_MAX - 60), 1);
    CHECK_EQ_U64(test, opening_ask(slots, &key, 2, INT64_MAX - 59), 0);
}

CTEST_SUITE("opening",
    { "a_stored_opening_is_taken_once", t_a_stored_opening_is_taken_once },
    { "a_refused_opening_is_taken_once", t_a_refused_opening_is_taken_once },
    { "another_person_read_or_thing_gets_nothing", t_another_person_read_or_thing_gets_nothing },
    { "an_answer_for_another_number_is_ignored", t_an_answer_for_another_number_is_ignored },
    { "a_slot_lives_60_seconds", t_a_slot_lives_60_seconds },
    { "a_late_answer_is_ignored", t_a_late_answer_is_ignored },
    { "a_second_answer_does_not_turn_refused_into_stored", t_a_second_answer_does_not_turn_refused_into_stored },
    { "an_expired_opening_stays_closed_when_the_clock_goes_back", t_an_expired_opening_stays_closed_when_the_clock_goes_back },
    { "a_clock_set_back_before_the_ask_closes_the_opening", t_a_clock_set_back_before_the_ask_closes_the_opening },
    { "a_number_in_use_is_refused", t_a_number_in_use_is_refused },
    { "a_second_ask_takes_the_old_slot", t_a_second_ask_takes_the_old_slot },
    { "sixteen_slots_are_full_at_the_seventeenth_ask", t_sixteen_slots_are_full_at_the_seventeenth_ask },
    { "a_thing_has_1_to_48_bytes_and_a_number_is_not_0", t_a_thing_has_1_to_48_bytes_and_a_number_is_not_0 },
    { "a_time_too_large_to_add_to_is_refused", t_a_time_too_large_to_add_to_is_refused })
