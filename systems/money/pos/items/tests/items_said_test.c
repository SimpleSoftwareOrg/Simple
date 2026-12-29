#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/pos/items/items.h"

static const char *const said_ours[] = {
    "the POS answer carried a value this server does not know",
    "the POS gave it a number another category has",
    "it now has POS settings a change from here would erase",
    "its POS name is too long to send back; give a new name too",
    "the POS made a new category instead of changing this one",
    "iCash didn't answer",
    "iCash didn't answer twice; check iCash, then change it again",
    "iCash's list came back incomplete; look in iCash first",
};

static void check_said(ctest_t *test, const char *reason, const char *till, bool cut) {
    items_said said = items_said_of(POS_STATE_FAILED, core_str_from_cstr(reason));
    CHECK(test, core_str_eq(said.till, core_str_from_cstr(till)));
    CHECK(test, said.cut == cut && said.own.len == 0);
}

static void t_the_words_of_this_server_are_not_the_till_s(ctest_t *test) {
    for (size_t index = 0; index < sizeof said_ours / sizeof said_ours[0]; index++) {
        items_said said = items_said_of(POS_STATE_FAILED, core_str_from_cstr(said_ours[index]));
        CHECK(test, core_str_eq(said.own, core_str_from_cstr(said_ours[index])));
        CHECK(test, said.till.len == 0 && !said.cut);
    }
    check_said(test, "iCash didn't answer.", "iCash didn't answer.", false);
}

static void t_the_till_said_nothing_while_a_change_waits(ctest_t *test) {
    items_said said = items_said_of(POS_STATE_WAITING, core_str_from_cstr("Not asked again yet"));
    CHECK(test, core_str_eq(said.own, core_str_from_cstr("Not asked again yet")) && said.till.len == 0 && !said.cut);
    said = items_said_of(POS_STATE_FAILED, core_str_from_cstr(""));
    CHECK(test, said.own.len == 0 && said.till.len == 0 && !said.cut);
}

static void t_an_answer_without_room_for_one_more_letter_was_cut(ctest_t *test) {
    check_said(test, "Sixty-four letters fill the place that is kept for the answer it",
               "Sixty-four letters fill the place that is kept for the answer it", true);
    check_said(test, "Sixty-three letters leave the room for one more letter as I say",
               "Sixty-three letters leave the room for one more letter as I say", false);
    check_said(test, "This answer was cut right behind a word, so that a space is last",
               "This answer was cut right behind a word, so that a space is last", true);
    check_said(test, "This answer was cut right behind a word, and a space is the end ",
               "This answer was cut right behind a word, and a space is the end", true);
}

static void t_wide_letters_are_cut_before_the_place_is_full(ctest_t *test) {
    char reason[POS_REASON_BYTES + 1] = {0};
    for (size_t index = 0; index < 31u; index++) memcpy(reason + 2u * index, "\xD0\xB1", 2u);
    check_said(test, reason, reason, false);
    reason[62] = 'a';
    check_said(test, reason, reason, true);
    memcpy(reason + 60, "\xE2\x82\xAC", 3u);
    check_said(test, reason, reason, true);
    reason[60] = '\0';
    check_said(test, reason, reason, false);
    memset(reason, 'a', 61u);
    memcpy(reason, "\xF0\x9F\x8D\xBA", 4u);
    memset(reason + 61, 0, 3u);
    check_said(test, reason, reason, true);
    reason[60] = '\0';
    check_said(test, reason, reason, false);
}

CTEST_SUITE("items_said",
            {"the_words_of_this_server_are_not_the_till_s", t_the_words_of_this_server_are_not_the_till_s},
            {"the_till_said_nothing_while_a_change_waits", t_the_till_said_nothing_while_a_change_waits},
            {"an_answer_without_room_for_one_more_letter_was_cut", t_an_answer_without_room_for_one_more_letter_was_cut},
            {"wide_letters_are_cut_before_the_place_is_full", t_wide_letters_are_cut_before_the_place_is_full})
