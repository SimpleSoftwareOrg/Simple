#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/askbook/askbook.h"
#include "lib/ds/askbook/tests/askbook_kit.h"

enum { FIRST = 1, NEXT = 5000 };

static askbook g_book;
static askbook g_before;

static void begin(void) {
    memset(&g_book, 0, sizeof g_book);
    memset(&g_before, 0, sizeof g_before);
}

static void refused(ctest_t *test, const askbook_question *question, askbook_rc wanted) {
    CHECK_EQ_U64(test, askbook_kit_ask(&g_book, question), wanted);
    CHECK_EQ_MEM(test, &g_book, sizeof g_book, &g_before, sizeof g_before);
}

static void accepted(ctest_t *test, const askbook_question *question) {
    begin();
    CHECK_EQ_U64(test, askbook_kit_ask(&g_book, question), ASKBOOK_APPLIED);
    CHECK_EQ_MEM(test, &g_book.asks[0].question, sizeof *question, question, sizeof *question);
    CHECK_EQ_U64(test, g_book.asks[0].asked_s, KIT_START_S);
    begin();
}

static void t_every_kind_is_kept_as_asked(ctest_t *test) {
    for (uint32_t kind = ASKBOOK_CONFIRM_EXAMPLES; kind <= ASKBOOK_PUBLIC_TEXT; kind++) {
        askbook_question question = askbook_kit_question(FIRST, (askbook_kind)kind);
        accepted(test, &question);
    }
}

static void t_an_unknown_kind_waits_and_is_refused(ctest_t *test) {
    askbook_question question = askbook_kit_question(FIRST, ASKBOOK_NO_KIND);
    begin();
    refused(test, &question, ASKBOOK_UNKNOWN_KIND);
    question.kind = (askbook_kind)(ASKBOOK_PUBLIC_TEXT + 1);
    refused(test, &question, ASKBOOK_UNKNOWN_KIND);
    CHECK(test, askbook_waits(&question));
}

static void t_an_unknown_fact_is_refused(ctest_t *test) {
    askbook_fact fact = {.kind = ASKBOOK_NO_FACT};
    begin();
    CHECK_EQ_U64(test, askbook_apply(&g_book, &fact), ASKBOOK_UNKNOWN_FACT);
    fact.kind = (askbook_fact_kind)(ASKBOOK_REPLIED + 1);
    CHECK_EQ_U64(test, askbook_apply(&g_book, &fact), ASKBOOK_UNKNOWN_FACT);
    CHECK_EQ_MEM(test, &g_book, sizeof g_book, &g_before, sizeof g_before);
}

static void t_an_ask_needs_key_person_and_asker(ctest_t *test) {
    askbook_question question = askbook_kit_question(FIRST, ASKBOOK_MONEY);
    begin();
    question.ask = (askbook_key){0};
    refused(test, &question, ASKBOOK_INCOMPLETE);
    question = askbook_kit_question(FIRST, ASKBOOK_MONEY);
    question.person = 0;
    refused(test, &question, ASKBOOK_INCOMPLETE);
    question = askbook_kit_question(FIRST, ASKBOOK_MONEY);
    question.asker = 0;
    refused(test, &question, ASKBOOK_INCOMPLETE);
}

static void t_an_approval_needs_its_paper(ctest_t *test) {
    static const askbook_kind kinds[] = {ASKBOOK_LIVE_ONLY_FOR_YOU, ASKBOOK_APPROVE, ASKBOOK_VERSION_FOR_ALL};
    begin();
    for (size_t index = 0; index < sizeof kinds / sizeof kinds[0]; index++) {
        askbook_question question = askbook_kit_question(FIRST, kinds[index]);
        question.paper = (askbook_paper){0};
        refused(test, &question, ASKBOOK_INCOMPLETE);
    }
}

static void t_live_only_for_you_says_where_and_how_far(ctest_t *test) {
    askbook_question question = askbook_kit_question(FIRST, ASKBOOK_LIVE_ONLY_FOR_YOU);
    question.place = ASKBOOK_ON_A_COPY;
    question.reach = ASKBOOK_ALL_USERS;
    accepted(test, &question);
    question.reach = ASKBOOK_NO_REACH;
    refused(test, &question, ASKBOOK_INCOMPLETE);
    question.reach = (askbook_reach)(ASKBOOK_ALL_USERS + 1);
    refused(test, &question, ASKBOOK_INCOMPLETE);
    question.reach = ASKBOOK_ONE_PERSON;
    question.place = ASKBOOK_NO_PLACE;
    refused(test, &question, ASKBOOK_INCOMPLETE);
    question.place = (askbook_place)(ASKBOOK_ON_A_COPY + 1);
    refused(test, &question, ASKBOOK_INCOMPLETE);
}

static void t_a_version_for_all_says_project_and_reason(ctest_t *test) {
    askbook_question question = askbook_kit_question(FIRST, ASKBOOK_VERSION_FOR_ALL);
    question.why = ASKBOOK_TOO_LITTLE_USE;
    accepted(test, &question);
    question.why = ASKBOOK_NO_REASON;
    refused(test, &question, ASKBOOK_INCOMPLETE);
    question.why = (askbook_why)(ASKBOOK_TOO_LITTLE_USE + 1);
    refused(test, &question, ASKBOOK_INCOMPLETE);
    question.why = ASKBOOK_PLAN_ASKS;
    question.project = 0;
    refused(test, &question, ASKBOOK_INCOMPLETE);
}

static void t_what_silence_may_settle_says_when_and_with_what(ctest_t *test) {
    askbook_question question = askbook_kit_question(FIRST, ASKBOOK_CHOOSE);
    begin();
    question.minutes = 0;
    refused(test, &question, ASKBOOK_INCOMPLETE);
    question.minutes = 1;
    question.recommended = 0;
    refused(test, &question, ASKBOOK_NO_SUCH_CHOICE);
    question.minutes = 0;
    question.undo = ASKBOOK_LASTS;
    accepted(test, &question);
}

static void t_at_most_four_choices(ctest_t *test) {
    askbook_question question = askbook_kit_question(FIRST, ASKBOOK_CHOOSE);
    question.choices = ASKBOOK_CHOICES;
    question.recommended = ASKBOOK_CHOICES;
    accepted(test, &question);
    question.choices = ASKBOOK_CHOICES + 1;
    refused(test, &question, ASKBOOK_NO_SUCH_CHOICE);
    question.choices = ASKBOOK_CHOICES - 1;
    refused(test, &question, ASKBOOK_NO_SUCH_CHOICE);
    question.choices = 0;
    question.recommended = 0;
    refused(test, &question, ASKBOOK_NO_SUCH_CHOICE);
}

static askbook_question question_of_the_faults(void) {
    askbook_question question = askbook_kit_question(FIRST, ASKBOOK_CHOOSE);
    question.asker = 9;
    question.undo = ASKBOOK_LASTS;
    question.choices = 0;
    question.recommended = 0;
    return question;
}

static void t_a_choice_without_choices_only_for_a_fault_that_lasts(ctest_t *test) {
    askbook_question question = question_of_the_faults();
    accepted(test, &question);
    question.asker = 8;
    refused(test, &question, ASKBOOK_NO_SUCH_CHOICE);
    question.asker = 10;
    refused(test, &question, ASKBOOK_NO_SUCH_CHOICE);
    question = question_of_the_faults();
    question.undo = ASKBOOK_CAN_BE_UNDONE;
    refused(test, &question, ASKBOOK_NO_SUCH_CHOICE);
    question = question_of_the_faults();
    question.recommended = 1;
    refused(test, &question, ASKBOOK_NO_SUCH_CHOICE);
    question.choices = KIT_CHOICES;
    accepted(test, &question);
}

static void t_a_fault_that_lasts_is_answered_with_yes_or_send_back(ctest_t *test) {
    static const askbook_answer words[] = {ASKBOOK_YES, ASKBOOK_SEND_BACK};
    askbook_question question = question_of_the_faults();
    askbook_fact choice = kit_word(FIRST, ASKBOOK_CHOICE);
    choice.choice = 1;
    for (size_t index = 0; index < sizeof words / sizeof words[0]; index++) {
        begin();
        CHECK_EQ_U64(test, askbook_kit_ask(&g_book, &question), ASKBOOK_APPLIED);
        CHECK_EQ_U64(test, askbook_apply(&g_book, &choice), ASKBOOK_NO_SUCH_CHOICE);
        CHECK_EQ_U64(test, kit_silent(&g_book, FIRST, UINT64_C(0) + KIT_START_S + KIT_YEAR_S), ASKBOOK_WAITS_FOR_A_PERSON);
        CHECK_EQ_U64(test, kit_say(&g_book, FIRST, words[index]), ASKBOOK_APPLIED);
        CHECK_EQ_U64(test, kit_settled(&g_book, FIRST)->answer, words[index]);
    }
}

static void fill(ctest_t *test, uint64_t end) {
    begin();
    for (uint64_t seq = FIRST; seq <= end; seq++) CHECK_EQ_U64(test, askbook_kit_ask_kind(&g_book, seq, ASKBOOK_START_THIS), ASKBOOK_APPLIED);
}

static void t_a_known_ask_is_not_asked_again(ctest_t *test) {
    fill(test, FIRST);
    CHECK_EQ_U64(test, askbook_kit_ask_kind(&g_book, FIRST, ASKBOOK_START_THIS), ASKBOOK_ASK_KNOWN);
    (void)kit_say(&g_book, FIRST, ASKBOOK_YES);
    CHECK_EQ_U64(test, askbook_kit_ask_kind(&g_book, FIRST, ASKBOOK_START_THIS), ASKBOOK_ASK_KNOWN);
}

static void t_five_hundred_and_twelve_asks_are_open_and_no_more(ctest_t *test) {
    askbook_question question = askbook_kit_question(NEXT, ASKBOOK_MONEY);
    fill(test, ASKBOOK_OPEN_MOST);
    memcpy(&g_before, &g_book, sizeof g_before);
    refused(test, &question, ASKBOOK_FULL);
    CHECK_EQ_U64(test, kit_say(&g_book, FIRST, ASKBOOK_YES), ASKBOOK_APPLIED);
    CHECK_EQ_U64(test, askbook_kit_ask(&g_book, &question), ASKBOOK_APPLIED);
    CHECK_EQ_U64(test, g_book.open, ASKBOOK_OPEN_MOST);
}

static void t_a_full_book_takes_nothing_back(ctest_t *test) {
    askbook_fact back = kit_take_back(FIRST, KIT_PERSON);
    fill(test, ASKBOOK_OPEN_MOST);
    (void)kit_say(&g_book, FIRST, ASKBOOK_YES);
    (void)askbook_kit_ask_kind(&g_book, NEXT, ASKBOOK_MONEY);
    CHECK_EQ_U64(test, askbook_apply(&g_book, &back), ASKBOOK_FULL);
    CHECK_EQ_U64(test, kit_say(&g_book, NEXT, ASKBOOK_YES), ASKBOOK_APPLIED);
    CHECK_EQ_U64(test, askbook_apply(&g_book, &back), ASKBOOK_APPLIED);
}

static void t_a_full_book_still_settles_the_sixth_choice(ctest_t *test) {
    askbook_question question = kit_choice(NEXT, KIT_OTHER);
    fill(test, ASKBOOK_OPEN_MOST - ASKBOOK_AGENT_CHOICES);
    for (uint64_t seq = 1; seq <= ASKBOOK_AGENT_CHOICES; seq++) {
        question.ask = kit_key(NEXT + seq);
        CHECK_EQ_U64(test, askbook_kit_ask(&g_book, &question), ASKBOOK_APPLIED);
    }
    question.ask = kit_key(NEXT);
    CHECK_EQ_U64(test, askbook_kit_ask(&g_book, &question), ASKBOOK_APPLIED);
    CHECK_EQ_U64(test, kit_settled(&g_book, NEXT)->how, ASKBOOK_BY_LIMIT);
    CHECK_EQ_U64(test, g_book.open, ASKBOOK_OPEN_MOST);
}

static bool known(uint64_t seq) {
    askbook_key key = kit_key(seq);
    return askbook_find(&g_book, &key) != NULL;
}

static void t_the_ask_that_was_settled_first_makes_room(ctest_t *test) {
    begin();
    for (uint64_t seq = FIRST; seq <= ASKBOOK_ROWS; seq++) {
        (void)askbook_kit_ask_kind(&g_book, seq, ASKBOOK_START_THIS);
        if (seq > 2) (void)kit_say(&g_book, seq, ASKBOOK_YES);
    }
    (void)kit_say(&g_book, 2, ASKBOOK_YES);
    CHECK_EQ_U64(test, g_book.count, ASKBOOK_ROWS);
    CHECK_EQ_U64(test, askbook_kit_ask_kind(&g_book, NEXT, ASKBOOK_MONEY), ASKBOOK_APPLIED);
    CHECK_EQ_U64(test, askbook_kit_ask_kind(&g_book, NEXT + 1, ASKBOOK_MONEY), ASKBOOK_APPLIED);
    CHECK_EQ_U64(test, g_book.count, ASKBOOK_ROWS);
    CHECK_EQ_U64(test, g_book.open, 3);
    CHECK(test, known(1) && known(2) && known(NEXT) && known(NEXT + 1));
    CHECK(test, !known(3) && !known(4) && known(5));
}

CTEST_SUITE("askbook_enter",
            {"every_kind_is_kept_as_asked", t_every_kind_is_kept_as_asked},
            {"an_unknown_kind_waits_and_is_refused", t_an_unknown_kind_waits_and_is_refused},
            {"an_unknown_fact_is_refused", t_an_unknown_fact_is_refused},
            {"an_ask_needs_key_person_and_asker", t_an_ask_needs_key_person_and_asker},
            {"an_approval_needs_its_paper", t_an_approval_needs_its_paper},
            {"live_only_for_you_says_where_and_how_far", t_live_only_for_you_says_where_and_how_far},
            {"a_version_for_all_says_project_and_reason", t_a_version_for_all_says_project_and_reason},
            {"what_silence_may_settle_says_when_and_with_what", t_what_silence_may_settle_says_when_and_with_what},
            {"at_most_four_choices", t_at_most_four_choices},
            {"a_choice_without_choices_only_for_a_fault_that_lasts", t_a_choice_without_choices_only_for_a_fault_that_lasts},
            {"a_fault_that_lasts_is_answered_with_yes_or_send_back", t_a_fault_that_lasts_is_answered_with_yes_or_send_back},
            {"a_known_ask_is_not_asked_again", t_a_known_ask_is_not_asked_again},
            {"five_hundred_and_twelve_asks_are_open_and_no_more", t_five_hundred_and_twelve_asks_are_open_and_no_more},
            {"a_full_book_takes_nothing_back", t_a_full_book_takes_nothing_back},
            {"a_full_book_still_settles_the_sixth_choice", t_a_full_book_still_settles_the_sixth_choice},
            {"the_ask_that_was_settled_first_makes_room", t_the_ask_that_was_settled_first_makes_room})
