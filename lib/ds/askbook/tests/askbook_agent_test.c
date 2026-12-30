#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/askbook/askbook.h"
#include "lib/ds/askbook/tests/askbook_kit.h"

enum { FIRST = 1, SIXTH = 6, SEVENTH = 7, EIGHTH = 8, NINTH = 9, TENTH = 10, DECIDED_CHOICE = 1 };

static askbook g_book;
static askbook g_before;
static askbook_question g_question;

static void begin(void) {
    memset(&g_book, 0, sizeof g_book);
}

static void refused(ctest_t *test, const askbook_fact *fact, askbook_rc wanted) {
    memcpy(&g_before, &g_book, sizeof g_before);
    CHECK_EQ_U64(test, askbook_apply(&g_book, fact), wanted);
    CHECK_EQ_MEM(test, &g_book, sizeof g_book, &g_before, sizeof g_before);
}

static void t_an_agent_cannot_settle_it(ctest_t *test) {
    static const askbook_kind kinds[] = {ASKBOOK_LIVE_ONLY_FOR_YOU, ASKBOOK_APPROVE, ASKBOOK_MONEY, ASKBOOK_VERSION_FOR_ALL,
                                         ASKBOOK_DELETE_FOR_GOOD, ASKBOOK_KEY_RIGHT_MACHINE, ASKBOOK_PUBLIC_TEXT};
    for (size_t index = 0; index < sizeof kinds / sizeof kinds[0]; index++) {
        askbook_fact fact = kit_decision(FIRST, 0);
        begin();
        CHECK_EQ_U64(test, askbook_kit_ask_kind(&g_book, FIRST, kinds[index]), ASKBOOK_APPLIED);
        fact.answer = ASKBOOK_YES;
        refused(test, &fact, ASKBOOK_WAITS_FOR_A_PERSON);
        fact.answer = ASKBOOK_SEND_BACK;
        refused(test, &fact, ASKBOOK_WAITS_FOR_A_PERSON);
    }
}

static void t_an_agent_without_a_decision_paper_may_not_settle(ctest_t *test) {
    askbook_fact fact = kit_decision(FIRST, DECIDED_CHOICE);
    begin();
    (void)askbook_kit_ask_kind(&g_book, FIRST, ASKBOOK_CHOOSE);
    fact.paper.length = 0;
    refused(test, &fact, ASKBOOK_NO_DECISION_PAPER);
    fact.paper = (askbook_paper){.length = 1};
    refused(test, &fact, ASKBOOK_NO_DECISION_PAPER);
    fact.paper = kit_paper(KIT_DECISION);
    CHECK_EQ_U64(test, askbook_apply(&g_book, &fact), ASKBOOK_APPLIED);
}

static void t_an_agent_decides_about_what_is_asked_now(ctest_t *test) {
    askbook_fact fact = kit_decision(FIRST, KIT_CHOICES + 1);
    begin();
    refused(test, &fact, ASKBOOK_NO_SUCH_ASK);
    (void)askbook_kit_ask_kind(&g_book, FIRST, ASKBOOK_CHOOSE);
    refused(test, &fact, ASKBOOK_NO_SUCH_CHOICE);
    fact.choice = DECIDED_CHOICE;
    (void)kit_newer(&g_book, FIRST, KIT_NEWER);
    refused(test, &fact, ASKBOOK_OTHER_PAPER);
    (void)kit_newer(&g_book, FIRST, KIT_PAPER);
    CHECK_EQ_U64(test, askbook_apply(&g_book, &fact), ASKBOOK_APPLIED);
    refused(test, &fact, ASKBOOK_ALREADY_SETTLED);
}

static void decide(void) {
    askbook_fact fact = kit_decision(FIRST, DECIDED_CHOICE);
    fact.person = KIT_PERSON;
    begin();
    (void)askbook_kit_ask_kind(&g_book, FIRST, ASKBOOK_CHOOSE);
    (void)askbook_apply(&g_book, &fact);
}

static void t_the_paper_is_still_named_after_a_restart(ctest_t *test) {
    askbook_paper paper = kit_paper(KIT_DECISION);
    const askbook_settlement *settled;
    decide();
    memcpy(&g_before, &g_book, sizeof g_before);
    decide();
    CHECK_EQ_MEM(test, &g_book, sizeof g_book, &g_before, sizeof g_before);
    settled = kit_settled(&g_book, FIRST);
    CHECK_EQ_U64(test, settled->how, ASKBOOK_BY_AGENT);
    CHECK_EQ_U64(test, settled->choice, DECIDED_CHOICE);
    CHECK_EQ_U64(test, settled->person, 0);
    CHECK_EQ_MEM(test, &settled->decision, sizeof settled->decision, &paper, sizeof paper);
}

static void ask_five(void) {
    begin();
    for (uint64_t seq = FIRST; seq < SIXTH; seq++) {
        askbook_question question = kit_choice(seq, KIT_PERSON);
        (void)askbook_kit_ask(&g_book, &question);
    }
}

static void t_the_sixth_choice_for_one_person_does_not_wait(ctest_t *test) {
    askbook_question question = kit_choice(SIXTH, KIT_PERSON);
    const askbook_settlement *settled;
    ask_five();
    CHECK_EQ_U64(test, g_book.open, ASKBOOK_AGENT_CHOICES);
    CHECK_EQ_U64(test, askbook_kit_ask(&g_book, &question), ASKBOOK_APPLIED);
    settled = kit_settled(&g_book, SIXTH);
    CHECK_EQ_U64(test, settled->how, ASKBOOK_BY_LIMIT);
    CHECK_EQ_U64(test, settled->answer, ASKBOOK_CHOICE);
    CHECK_EQ_U64(test, settled->choice, KIT_RECOMMENDED);
    CHECK_EQ_U64(test, settled->time_s, KIT_START_S);
    CHECK_EQ_U64(test, g_book.open, ASKBOOK_AGENT_CHOICES);
}

static void t_the_sixth_choice_waits_when_it_cannot_be_undone(ctest_t *test) {
    askbook_question question = kit_choice(SIXTH, KIT_PERSON);
    ask_five();
    question.undo = ASKBOOK_LASTS;
    CHECK_EQ_U64(test, askbook_kit_ask(&g_book, &question), ASKBOOK_APPLIED);
    CHECK_EQ_U64(test, kit_settled(&g_book, SIXTH)->how, ASKBOOK_STANDS_OPEN);
    CHECK_EQ_U64(test, g_book.open, SIXTH);
    CHECK_EQ_U64(test, kit_silent(&g_book, FIRST, KIT_START_S + KIT_YEAR_S), ASKBOOK_APPLIED);
    question = kit_choice(SEVENTH, KIT_PERSON);
    CHECK_EQ_U64(test, askbook_kit_ask(&g_book, &question), ASKBOOK_APPLIED);
    CHECK_EQ_U64(test, kit_settled(&g_book, SEVENTH)->how, ASKBOOK_BY_LIMIT);
}

static void waits(ctest_t *test, const askbook_question *question) {
    CHECK_EQ_U64(test, askbook_kit_ask(&g_book, question), ASKBOOK_APPLIED);
    CHECK_EQ_U64(test, kit_settled(&g_book, question->ask.seq)->how, ASKBOOK_STANDS_OPEN);
}

static void t_the_limit_is_for_choices_of_agents_and_one_person(ctest_t *test) {
    askbook_question question = kit_choice(SIXTH, KIT_OTHER);
    ask_five();
    waits(test, &question);
    question = kit_choice(SEVENTH, KIT_PERSON);
    question.from = ASKBOOK_FROM_OTHERS;
    waits(test, &question);
    question = askbook_kit_question(EIGHTH, ASKBOOK_CONFIRM_EXAMPLES);
    question.from = ASKBOOK_FROM_AGENT;
    waits(test, &question);
    CHECK_EQ_U64(test, kit_silent(&g_book, FIRST, KIT_START_S + KIT_YEAR_S), ASKBOOK_APPLIED);
    question = kit_choice(NINTH, KIT_PERSON);
    waits(test, &question);
    question = kit_choice(TENTH, KIT_PERSON);
    CHECK_EQ_U64(test, askbook_kit_ask(&g_book, &question), ASKBOOK_APPLIED);
    CHECK_EQ_U64(test, kit_settled(&g_book, TENTH)->how, ASKBOOK_BY_LIMIT);
}

static void t_an_ask_without_an_item_counts_for_the_limit(ctest_t *test) {
    askbook_question question;
    begin();
    for (uint64_t seq = FIRST; seq <= SIXTH; seq++) {
        question = kit_choice(seq, KIT_PERSON);
        question.item = (askbook_key){0};
        CHECK_EQ_U64(test, askbook_kit_ask(&g_book, &question), ASKBOOK_APPLIED);
    }
    CHECK_EQ_U64(test, kit_settled(&g_book, SIXTH - 1)->how, ASKBOOK_STANDS_OPEN);
    CHECK_EQ_U64(test, kit_settled(&g_book, SIXTH)->how, ASKBOOK_BY_LIMIT);
}

static void t_a_person_overrules_what_the_limit_settled(ctest_t *test) {
    askbook_fact fact = kit_word(SIXTH, ASKBOOK_CHOICE);
    g_question = kit_choice(SIXTH, KIT_PERSON);
    ask_five();
    (void)askbook_kit_ask(&g_book, &g_question);
    fact.kind = ASKBOOK_OVERRULED;
    fact.choice = KIT_CHOICES;
    CHECK_EQ_U64(test, askbook_apply(&g_book, &fact), ASKBOOK_APPLIED);
    CHECK_EQ_U64(test, kit_settled(&g_book, SIXTH)->overruled, ASKBOOK_BY_LIMIT);
    CHECK_EQ_U64(test, kit_settled(&g_book, SIXTH)->choice, KIT_CHOICES);
}

CTEST_SUITE("askbook_agent",
            {"an_agent_cannot_settle_it", t_an_agent_cannot_settle_it},
            {"an_agent_without_a_decision_paper_may_not_settle", t_an_agent_without_a_decision_paper_may_not_settle},
            {"an_agent_decides_about_what_is_asked_now", t_an_agent_decides_about_what_is_asked_now},
            {"the_paper_is_still_named_after_a_restart", t_the_paper_is_still_named_after_a_restart},
            {"the_sixth_choice_for_one_person_does_not_wait", t_the_sixth_choice_for_one_person_does_not_wait},
            {"the_sixth_choice_waits_when_it_cannot_be_undone", t_the_sixth_choice_waits_when_it_cannot_be_undone},
            {"the_limit_is_for_choices_of_agents_and_one_person", t_the_limit_is_for_choices_of_agents_and_one_person},
            {"an_ask_without_an_item_counts_for_the_limit", t_an_ask_without_an_item_counts_for_the_limit},
            {"a_person_overrules_what_the_limit_settled", t_a_person_overrules_what_the_limit_settled})
