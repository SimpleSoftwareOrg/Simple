#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/club/reads/club_reads.h"
#include "ctest/ctest.h"

enum { CHANGES = CLUB_READS_UNREADABLE + 1 };

typedef struct told {
    uint32_t counts[CHANGES];
    uint32_t total;
} told;

static const char BASE[] =
    "never green hat\nhidden profile-gone\n"
    "person owner\n"
    "call cases get case-a\nanswer shown\n> Case case-a | open; inside\n> Access: the owners, staff-a\n"
    "call cases \"action\":\"audit\"\nanswer shown\n> erase | profile-gone\n"
    "erased cases person profile-gone\nanswer error\n> Not found: there is no profile profile-gone\n"
    "person staff\n"
    "call cases get case-a\nanswer error\n> Not found: there is no case case-a\n"
    "call knowhow list\nanswer shown\n> 1 | Opening the bar\n> 2 | Closing the bar\n"
    "erased cases person profile-gone\nanswer error\n> Not found: there is no profile profile-gone\n";

static char before_text[CLUB_READS_BYTES];
static char after_text[CLUB_READS_BYTES];
static told seen;

static void keep(void *context, const club_reads_finding *finding) {
    told *into = context;
    into->counts[finding->change]++;
    into->total++;
}

static club_reads_verdict compared(const char *before, const char *after) {
    club_reads_teller teller = {.tell = keep, .context = &seen};
    memset(&seen, 0, sizeof seen);
    return club_reads_compare(core_str_from_cstr(before), core_str_from_cstr(after), &teller);
}

static bool swap(char *text, const char *old, const char *new_text) {
    char *place = strstr(text, old);
    size_t old_len = strlen(old);
    size_t new_len = strlen(new_text);
    if (place == NULL || strlen(text) + new_len >= CLUB_READS_BYTES) return false;
    memmove(place + new_len, place + old_len, strlen(place + old_len) + 1u);
    memcpy(place, new_text, new_len);
    return true;
}

static bool becomes(const char *old, const char *new_text, club_reads_verdict verdict, club_reads_change change) {
    memcpy(before_text, BASE, sizeof BASE);
    memcpy(after_text, BASE, sizeof BASE);
    if (!swap(after_text, old, new_text) || compared(before_text, after_text) != verdict) return false;
    return seen.counts[change] > 0u;
}

static void t_the_same_answers_say_nothing(ctest_t *test) {
    CHECK_EQ_U64(test, compared(BASE, BASE), CLUB_READS_SAME);
    CHECK_EQ_U64(test, seen.total, 0);
}

static void t_less_is_shown(ctest_t *test) {
    CHECK(test, becomes("> Access: the owners, staff-a\n", "", CLUB_READS_SHOWN, CLUB_READS_CHANGED));
    CHECK(test, becomes("the owners, staff-a", "the owners", CLUB_READS_SHOWN, CLUB_READS_CHANGED));
    CHECK(test, becomes(" | open; inside", "; inside", CLUB_READS_SHOWN, CLUB_READS_CHANGED));
    CHECK_EQ_U64(test, seen.total, 1);
}

static void t_more_in_cases_needs_a_yes(ctest_t *test) {
    CHECK(test, becomes("> Access: the owners, staff-a\n", "> Access: the owners, staff-a\n> Contact: a\n", CLUB_READS_ASK, CLUB_READS_MORE));
    CHECK(test, becomes("the owners, staff-a", "the owners, staff-a, staff-b", CLUB_READS_ASK, CLUB_READS_MORE));
    CHECK(test, becomes("open; inside", "shut; inside", CLUB_READS_ASK, CLUB_READS_MORE));
    CHECK(test, becomes("open; inside", "open; inside; cases: 2", CLUB_READS_ASK, CLUB_READS_MORE));
}

static void t_a_shorter_answer_can_show_more(ctest_t *test) {
    CHECK(test, becomes("> Case case-a | open; inside\n> Access: the owners, staff-a\n", "> Victim\n", CLUB_READS_ASK, CLUB_READS_MORE));
    CHECK(test, becomes("> Access: the owners, staff-a\n", "> Case case-a | open; inside\n", CLUB_READS_ASK, CLUB_READS_MORE));
}

static void t_not_found_turning_into_anything_is_more(ctest_t *test) {
    CHECK(test, becomes("answer error\n> Not found: there is no case case-a\n", "answer shown\n> Case case-a\n", CLUB_READS_ASK, CLUB_READS_MORE));
    CHECK(test, becomes("answer error\n> Not found: there is no case case-a\n", "answer shown\n", CLUB_READS_ASK, CLUB_READS_MORE));
    CHECK(test, becomes("Not found: there is no case case-a", "Refused", CLUB_READS_ASK, CLUB_READS_MORE));
    CHECK(test, becomes("> Not found: there is no case case-a\n", "", CLUB_READS_ASK, CLUB_READS_MORE));
    CHECK(test, becomes("there is no case case-a", "", CLUB_READS_ASK, CLUB_READS_MORE));
}

static void t_an_answer_that_became_an_error_is_refused(ctest_t *test) {
    CHECK(test, becomes("answer shown\n> Case", "answer error\n> Case", CLUB_READS_NEVER, CLUB_READS_ERROR));
    CHECK(test, becomes("answer shown\n> 1 |", "answer error\n> 1 |", CLUB_READS_NEVER, CLUB_READS_ERROR));
}

static void t_access_taken_away_needs_a_yes(ctest_t *test) {
    static const char old[] = "answer shown\n> Case case-a | open; inside\n> Access: the owners, staff-a\n";
    static const char list[] = "answer shown\n> 1 | Opening the bar\n> 2 | Closing the bar\n";
    CHECK(test, becomes(old, "answer error\n> Not found: there is no case case-a\n", CLUB_READS_ASK, CLUB_READS_TAKEN));
    CHECK(test, becomes(old, "answer error\n> Refused: you may not do this; nothing\n", CLUB_READS_ASK, CLUB_READS_TAKEN));
    CHECK(test, becomes(list, "answer error\n> Refused: the know-how base is for staff and owners signed in\n", CLUB_READS_ASK, CLUB_READS_TAKEN));
    CHECK(test, becomes(old, "answer error\n> Refused: this service token may not use this action. Nothing changed.\n", CLUB_READS_ASK, CLUB_READS_TAKEN));
    CHECK(test, becomes(old, "answer error\n> Refused: the arguments must be one object\n", CLUB_READS_NEVER, CLUB_READS_ERROR));
    CHECK(test, becomes(old, "answer error\n> Failed: not available\n", CLUB_READS_NEVER, CLUB_READS_ERROR));
    CHECK(test, becomes(old, "answer error\n> Not found: there is no case case-a\n> Failed\n", CLUB_READS_NEVER, CLUB_READS_ERROR));
    CHECK(test, becomes(old, "answer error\n", CLUB_READS_NEVER, CLUB_READS_ERROR));
}

static void t_the_words_of_access_are_the_real_ones(ctest_t *test) {
    static const char list[] = "answer shown\n> 1 | Opening the bar\n> 2 | Closing the bar\n";
    CHECK(test, becomes(list, "answer error\n> Not found: there is no know-how article 4.\n", CLUB_READS_ASK, CLUB_READS_TAKEN));
    CHECK(test, becomes(list, "answer error\n> Refused: case files are for owners and the people they grant, signed in\n", CLUB_READS_ASK, CLUB_READS_TAKEN));
    CHECK(test, becomes(list, "answer error\n> Not found: article 4 does not keep that version\n", CLUB_READS_NEVER, CLUB_READS_ERROR));
}

static void t_only_the_owners_audit_shows_the_number(ctest_t *test) {
    static const char audit[] = "call knowhow list\n";
    CHECK(test, becomes("open; inside", "open; profile-gone", CLUB_READS_NEVER, CLUB_READS_WORD_SEEN));
    CHECK(test, becomes("Closing the bar", "profile-gone", CLUB_READS_NEVER, CLUB_READS_WORD_SEEN));
    CHECK(test, becomes(audit, "call cases \"action\":\"audit\"\nanswer shown\n> profile-gone\ncall knowhow list\n", CLUB_READS_NEVER, CLUB_READS_WORD_SEEN));
    CHECK(test, becomes("hidden profile-gone\n", "", CLUB_READS_NEVER, CLUB_READS_WORD_GONE));
    CHECK(test, becomes("never green hat\n", "hidden green hat\n", CLUB_READS_NEVER, CLUB_READS_WORD_GONE));
}

static void t_more_outside_cases_is_shown(ctest_t *test) {
    CHECK(test, becomes("> 2 | Closing the bar\n", "> 2 | Closing the bar\n> 3 | New\n", CLUB_READS_SHOWN, CLUB_READS_MORE_ELSEWHERE));
    CHECK_EQ_U64(test, seen.total, 1);
}

static void t_new_calls(ctest_t *test) {
    CHECK(test, becomes("call knowhow list\n", "call knowhow status\nanswer shown\n> 2\ncall knowhow list\n", CLUB_READS_SHOWN, CLUB_READS_NEW));
    CHECK(test, becomes("call knowhow list\n", "call cases list\nanswer shown\n> 2\ncall knowhow list\n", CLUB_READS_ASK, CLUB_READS_NEW_IN_CASES));
    CHECK(test, becomes("call knowhow list\n", "call cases list\nanswer error\n> No\ncall knowhow list\n", CLUB_READS_SHOWN, CLUB_READS_NEW));
}

static void t_what_is_gone_needs_a_yes(ctest_t *test) {
    CHECK(test, becomes("call knowhow list\nanswer shown\n> 1 | Opening the bar\n> 2 | Closing the bar\n", "", CLUB_READS_ASK, CLUB_READS_CALL_GONE));
    CHECK(test, becomes("person staff\n", "person guest\n", CLUB_READS_ASK, CLUB_READS_PERSON_GONE));
}

static void t_the_erased_profile_has_no_yes(ctest_t *test) {
    static const char tail[] = "erased cases person profile-gone\nanswer error\n> Not found: there is no profile profile-gone\n";
    CHECK(test, becomes("erased cases person", "call cases person", CLUB_READS_NEVER, CLUB_READS_ERASED_CHANGED));
    CHECK(test, becomes("no profile profile-gone", "such profile", CLUB_READS_NEVER, CLUB_READS_ERASED_CHANGED));
    CHECK(test, becomes(tail, "", CLUB_READS_NEVER, CLUB_READS_ERASED_GONE));
    CHECK(test, becomes("never green hat", "never red hat", CLUB_READS_NEVER, CLUB_READS_WORD_GONE));
    CHECK(test, becomes("Closing the bar", "Closing, green hat", CLUB_READS_NEVER, CLUB_READS_WORD_SEEN));
    CHECK(test, becomes("Closing the bar", "a green hat or two", CLUB_READS_NEVER, CLUB_READS_WORD_SEEN));
}

static void t_the_erased_profile_stays_when_a_person_goes(ctest_t *test) {
    char *owner = after_text;
    memcpy(after_text, BASE, sizeof BASE);
    owner = strstr(after_text, "person staff\n");
    CHECK(test, owner != NULL);
    if (owner != NULL) *owner = 0;
    CHECK_EQ_U64(test, compared(BASE, after_text), CLUB_READS_ASK);
    CHECK_EQ_U64(test, seen.counts[CLUB_READS_ERASED_GONE], 0);
    CHECK_EQ_U64(test, seen.counts[CLUB_READS_PERSON_GONE], 3);
    CHECK(test, swap(after_text, "erased cases person profile-gone\nanswer error\n> Not found: there is no profile profile-gone\n", ""));
    CHECK_EQ_U64(test, compared(BASE, after_text), CLUB_READS_NEVER);
    CHECK_EQ_U64(test, seen.counts[CLUB_READS_ERASED_GONE], 2);
}

static void t_what_cannot_be_read_is_refused(ctest_t *test) {
    CHECK(test, becomes("person staff\n", "person owner\n", CLUB_READS_BROKEN, CLUB_READS_UNREADABLE));
    CHECK(test, becomes("call knowhow list\n", "call cases get case-a\n", CLUB_READS_BROKEN, CLUB_READS_UNREADABLE));
    CHECK(test, becomes("answer shown\n", "answer maybe\n", CLUB_READS_BROKEN, CLUB_READS_UNREADABLE));
    CHECK(test, becomes("answer shown\n", "", CLUB_READS_BROKEN, CLUB_READS_UNREADABLE));
    CHECK(test, becomes("> 1 |", "1 |", CLUB_READS_BROKEN, CLUB_READS_UNREADABLE));
    CHECK(test, becomes("never green hat\nhidden profile-gone\n", "", CLUB_READS_BROKEN, CLUB_READS_UNREADABLE));
    CHECK_EQ_U64(test, compared(BASE, ""), CLUB_READS_BROKEN);
    CHECK_EQ_U64(test, compared("", BASE), CLUB_READS_BROKEN);
}

CTEST_SUITE("club_reads_compare",
            {"the_same_answers_say_nothing", t_the_same_answers_say_nothing},
            {"less_is_shown", t_less_is_shown},
            {"more_in_cases_needs_a_yes", t_more_in_cases_needs_a_yes},
            {"a_shorter_answer_can_show_more", t_a_shorter_answer_can_show_more},
            {"not_found_turning_into_anything_is_more", t_not_found_turning_into_anything_is_more},
            {"an_answer_that_became_an_error_is_refused", t_an_answer_that_became_an_error_is_refused},
            {"access_taken_away_needs_a_yes", t_access_taken_away_needs_a_yes},
            {"the_words_of_access_are_the_real_ones", t_the_words_of_access_are_the_real_ones},
            {"only_the_owners_audit_shows_the_number", t_only_the_owners_audit_shows_the_number},
            {"more_outside_cases_is_shown", t_more_outside_cases_is_shown},
            {"new_calls", t_new_calls},
            {"what_is_gone_needs_a_yes", t_what_is_gone_needs_a_yes},
            {"the_erased_profile_has_no_yes", t_the_erased_profile_has_no_yes},
            {"the_erased_profile_stays_when_a_person_goes", t_the_erased_profile_stays_when_a_person_goes},
            {"what_cannot_be_read_is_refused", t_what_cannot_be_read_is_refused})
