#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/askbook/askbook.h"
#include "lib/ds/askbook/tests/askbook_kit.h"

enum { FIRST = 1, DUE_S = KIT_START_S + KIT_MINUTES * ASKBOOK_MINUTE_S, LATE_S = DUE_S + KIT_YEAR_S };

static askbook g_book;
static askbook g_before;
static askbook_fact g_fact;

static void begin(askbook_kind kind) {
    memset(&g_book, 0, sizeof g_book);
    (void)askbook_kit_ask_kind(&g_book, FIRST, kind);
}

static void refused(ctest_t *test, const askbook_fact *fact, askbook_rc wanted) {
    memcpy(&g_before, &g_book, sizeof g_before);
    CHECK_EQ_U64(test, askbook_apply(&g_book, fact), wanted);
    CHECK_EQ_MEM(test, &g_book, sizeof g_book, &g_before, sizeof g_before);
}

static void late_no(void) {
    g_fact = kit_word(FIRST, ASKBOOK_SEND_BACK);
    g_fact.kind = ASKBOOK_OVERRULED;
    g_fact.time_s = LATE_S;
}

static void t_a_late_no_overrules_silence(ctest_t *test) {
    late_no();
    begin(ASKBOOK_CHOOSE);
    refused(test, &g_fact, ASKBOOK_STILL_OPEN);
    CHECK_EQ_U64(test, kit_silent(&g_book, FIRST, DUE_S), ASKBOOK_APPLIED);
    g_fact.kind = ASKBOOK_ANSWERED;
    refused(test, &g_fact, ASKBOOK_ALREADY_SETTLED);
    g_fact.kind = ASKBOOK_OVERRULED;
    CHECK_EQ_U64(test, askbook_apply(&g_book, &g_fact), ASKBOOK_APPLIED);
    CHECK_EQ_U64(test, kit_settled(&g_book, FIRST)->how, ASKBOOK_BY_PERSON);
    CHECK_EQ_U64(test, kit_settled(&g_book, FIRST)->overruled, ASKBOOK_BY_SILENCE);
    CHECK_EQ_U64(test, kit_settled(&g_book, FIRST)->answer, ASKBOOK_SEND_BACK);
    CHECK_EQ_U64(test, kit_settled(&g_book, FIRST)->time_s, LATE_S);
    CHECK_EQ_U64(test, g_book.open, 0);
    refused(test, &g_fact, ASKBOOK_ALREADY_SETTLED);
}

static void t_a_late_no_overrules_an_agent_and_keeps_the_paper(ctest_t *test) {
    begin(ASKBOOK_CHOOSE);
    g_fact = kit_decision(FIRST, 1);
    CHECK_EQ_U64(test, askbook_apply(&g_book, &g_fact), ASKBOOK_APPLIED);
    late_no();
    CHECK_EQ_U64(test, askbook_apply(&g_book, &g_fact), ASKBOOK_APPLIED);
    CHECK_EQ_U64(test, kit_settled(&g_book, FIRST)->overruled, ASKBOOK_BY_AGENT);
    CHECK_EQ_U64(test, kit_settled(&g_book, FIRST)->decision.hash[ASKBOOK_HASH_BYTES - 1], KIT_DECISION);
}

static void t_overruling_has_the_rules_of_an_answer(ctest_t *test) {
    late_no();
    begin(ASKBOOK_CHOOSE);
    (void)kit_silent(&g_book, FIRST, DUE_S);
    g_fact.person = KIT_OTHER;
    refused(test, &g_fact, ASKBOOK_MAY_NOT);
    g_fact.person = KIT_PERSON;
    g_fact.answer = ASKBOOK_LATER;
    refused(test, &g_fact, ASKBOOK_NO_SUCH_CHOICE);
    g_fact.answer = ASKBOOK_SEND_BACK;
    CHECK_EQ_U64(test, kit_newer(&g_book, FIRST, KIT_NEWER), ASKBOOK_APPLIED);
    refused(test, &g_fact, ASKBOOK_OTHER_PAPER);
    g_fact.ask = kit_key(FIRST + 1);
    refused(test, &g_fact, ASKBOOK_NO_SUCH_ASK);
}

static void t_an_answer_taken_back_opens_the_ask_again(ctest_t *test) {
    askbook_fact back = kit_take_back(FIRST, KIT_PERSON);
    begin(ASKBOOK_CONFIRM_EXAMPLES);
    refused(test, &back, ASKBOOK_STILL_OPEN);
    CHECK_EQ_U64(test, kit_say(&g_book, FIRST, ASKBOOK_YES), ASKBOOK_APPLIED);
    back.time_s = LATE_S;
    CHECK_EQ_U64(test, askbook_apply(&g_book, &back), ASKBOOK_APPLIED);
    CHECK_EQ_U64(test, kit_settled(&g_book, FIRST)->how, ASKBOOK_STANDS_OPEN);
    CHECK_EQ_U64(test, g_book.open, 1);
    CHECK_EQ_U64(test, kit_silent(&g_book, FIRST, LATE_S + KIT_MINUTES * ASKBOOK_MINUTE_S - 1), ASKBOOK_NOT_DUE);
    CHECK_EQ_U64(test, kit_say(&g_book, FIRST, ASKBOOK_SEND_BACK), ASKBOOK_APPLIED);
    CHECK_EQ_U64(test, askbook_apply(&g_book, &back), ASKBOOK_APPLIED);
    CHECK_EQ_U64(test, kit_silent(&g_book, FIRST, LATE_S + KIT_MINUTES * ASKBOOK_MINUTE_S), ASKBOOK_APPLIED);
}

static void t_not_after_the_next_step_has_ended(ctest_t *test) {
    askbook_fact back = kit_take_back(FIRST, KIT_PERSON);
    begin(ASKBOOK_CONFIRM_EXAMPLES);
    (void)kit_say(&g_book, FIRST, ASKBOOK_YES);
    back.step_open = false;
    refused(test, &back, ASKBOOK_STEP_ENDED);
}

static void t_not_by_somebody_else(ctest_t *test) {
    askbook_fact back = kit_take_back(FIRST, KIT_OTHER);
    begin(ASKBOOK_CONFIRM_EXAMPLES);
    (void)kit_say(&g_book, FIRST, ASKBOOK_YES);
    refused(test, &back, ASKBOOK_MAY_NOT);
    back.person = 0;
    back.owner = true;
    refused(test, &back, ASKBOOK_MAY_NOT);
    back.person = KIT_OWNER;
    CHECK_EQ_U64(test, askbook_apply(&g_book, &back), ASKBOOK_APPLIED);
}

static void t_the_person_who_was_asked_cannot_take_back_the_word_of_an_owner(ctest_t *test) {
    g_fact = kit_word(FIRST, ASKBOOK_YES);
    begin(ASKBOOK_CONFIRM_EXAMPLES);
    g_fact.person = KIT_OWNER;
    g_fact.owner = true;
    CHECK_EQ_U64(test, askbook_apply(&g_book, &g_fact), ASKBOOK_APPLIED);
    g_fact = kit_take_back(FIRST, KIT_PERSON);
    refused(test, &g_fact, ASKBOOK_MAY_NOT);
}

static void t_not_for_money(ctest_t *test) {
    askbook_fact back = kit_take_back(FIRST, KIT_PERSON);
    begin(ASKBOOK_MONEY);
    CHECK_EQ_U64(test, kit_say(&g_book, FIRST, ASKBOOK_YES), ASKBOOK_APPLIED);
    refused(test, &back, ASKBOOK_CANNOT_BE_UNDONE);
}

static void t_what_no_person_said_is_not_taken_back(ctest_t *test) {
    askbook_fact back = kit_take_back(FIRST, KIT_PERSON);
    begin(ASKBOOK_CHOOSE);
    (void)kit_silent(&g_book, FIRST, DUE_S);
    back.owner = true;
    refused(test, &back, ASKBOOK_NOT_ANSWERED);
    back.ask = kit_key(FIRST + 1);
    refused(test, &back, ASKBOOK_NO_SUCH_ASK);
}

CTEST_SUITE("askbook_again",
            {"a_late_no_overrules_silence", t_a_late_no_overrules_silence},
            {"a_late_no_overrules_an_agent_and_keeps_the_paper", t_a_late_no_overrules_an_agent_and_keeps_the_paper},
            {"overruling_has_the_rules_of_an_answer", t_overruling_has_the_rules_of_an_answer},
            {"an_answer_taken_back_opens_the_ask_again", t_an_answer_taken_back_opens_the_ask_again},
            {"an_answer_is_not_taken_back_after_the_next_step_has_ended", t_not_after_the_next_step_has_ended},
            {"an_answer_is_not_taken_back_by_somebody_else", t_not_by_somebody_else},
            {"the_word_of_an_owner_is_not_taken_back_by_the_person_asked", t_the_person_who_was_asked_cannot_take_back_the_word_of_an_owner},
            {"an_answer_is_not_taken_back_for_money", t_not_for_money},
            {"what_no_person_said_is_not_taken_back", t_what_no_person_said_is_not_taken_back})
