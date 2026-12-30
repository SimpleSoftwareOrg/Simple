#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/askbook/askbook.h"
#include "lib/ds/askbook/tests/askbook_kit.h"

enum { FIRST = 1, DUE_S = KIT_START_S + KIT_MINUTES * ASKBOOK_MINUTE_S, LATE_S = DUE_S + KIT_YEAR_S };

static askbook g_book;
static askbook g_before;

static void begin(askbook_kind kind) {
    memset(&g_book, 0, sizeof g_book);
    (void)askbook_kit_ask_kind(&g_book, FIRST, kind);
    memcpy(&g_before, &g_book, sizeof g_before);
}

static void refused(ctest_t *test, const askbook_fact *fact, askbook_rc wanted) {
    CHECK_EQ_U64(test, askbook_apply(&g_book, fact), wanted);
    CHECK_EQ_MEM(test, &g_book, sizeof g_book, &g_before, sizeof g_before);
}

static void t_yes_and_send_back_settle(ctest_t *test) {
    begin(ASKBOOK_LIVE_ONLY_FOR_YOU);
    CHECK_EQ_U64(test, kit_say(&g_book, FIRST, ASKBOOK_YES), ASKBOOK_APPLIED);
    CHECK_EQ_U64(test, kit_settled(&g_book, FIRST)->how, ASKBOOK_BY_PERSON);
    CHECK_EQ_U64(test, kit_settled(&g_book, FIRST)->answer, ASKBOOK_YES);
    CHECK_EQ_U64(test, kit_settled(&g_book, FIRST)->person, KIT_PERSON);
    CHECK_EQ_U64(test, kit_settled(&g_book, FIRST)->overruled, ASKBOOK_STANDS_OPEN);
    CHECK_EQ_U64(test, g_book.open, 0);
    begin(ASKBOOK_LIVE_ONLY_FOR_YOU);
    CHECK_EQ_U64(test, kit_say(&g_book, FIRST, ASKBOOK_SEND_BACK), ASKBOOK_APPLIED);
    CHECK_EQ_U64(test, kit_settled(&g_book, FIRST)->answer, ASKBOOK_SEND_BACK);
}

static void t_a_question_back_leaves_it_open(ctest_t *test) {
    begin(ASKBOOK_LIVE_ONLY_FOR_YOU);
    CHECK_EQ_U64(test, kit_say(&g_book, FIRST, ASKBOOK_QUESTION_BACK), ASKBOOK_APPLIED);
    CHECK_EQ_U64(test, kit_settled(&g_book, FIRST)->how, ASKBOOK_STANDS_OPEN);
    CHECK_EQ_U64(test, g_book.open, 1);
    CHECK_EQ_U64(test, kit_say(&g_book, FIRST, ASKBOOK_YES), ASKBOOK_APPLIED);
}

static void t_only_the_person_or_an_owner_answers(ctest_t *test) {
    askbook_fact fact = kit_word(FIRST, ASKBOOK_YES);
    begin(ASKBOOK_APPROVE);
    fact.person = KIT_OTHER;
    fact.team = true;
    refused(test, &fact, ASKBOOK_MAY_NOT);
    fact.person = 0;
    fact.owner = true;
    refused(test, &fact, ASKBOOK_MAY_NOT);
    fact.person = KIT_OWNER;
    CHECK_EQ_U64(test, askbook_apply(&g_book, &fact), ASKBOOK_APPLIED);
    CHECK_EQ_U64(test, kit_settled(&g_book, FIRST)->person, KIT_OWNER);
}

static void begin_for(askbook_kind kind, uint32_t project) {
    askbook_question question = askbook_kit_question(FIRST, kind);
    question.project = project;
    memset(&g_book, 0, sizeof g_book);
    (void)askbook_kit_ask(&g_book, &question);
    memcpy(&g_before, &g_book, sizeof g_before);
}

static void t_a_team_settles_live_only_for_you(ctest_t *test) {
    static const askbook_answer words[] = {ASKBOOK_YES, ASKBOOK_SEND_BACK};
    for (uint32_t index = 0; index < sizeof words / sizeof words[0]; index++) {
        static askbook_fact fact;
        fact = kit_word(FIRST, words[index]);
        begin_for(ASKBOOK_LIVE_ONLY_FOR_YOU, KIT_PROJECT);
        fact.person = KIT_OTHER;
        refused(test, &fact, ASKBOOK_MAY_NOT);
        fact.team = true;
        CHECK_EQ_U64(test, askbook_apply(&g_book, &fact), ASKBOOK_APPLIED);
        CHECK_EQ_U64(test, kit_settled(&g_book, FIRST)->person, KIT_OTHER);
        CHECK_EQ_U64(test, kit_settled(&g_book, FIRST)->answer, words[index]);
    }
}

static void t_a_team_settles_no_kind_but_the_two_of_a_version(ctest_t *test) {
    askbook_fact fact = kit_word(FIRST, ASKBOOK_SEND_BACK);
    fact.person = KIT_OTHER;
    fact.team = true;
    for (uint32_t kind = ASKBOOK_CONFIRM_EXAMPLES; kind <= ASKBOOK_PUBLIC_TEXT; kind++) {
        if (kind == ASKBOOK_LIVE_ONLY_FOR_YOU || kind == ASKBOOK_VERSION_FOR_ALL) continue;
        begin_for((askbook_kind)kind, KIT_PROJECT);
        CHECK_EQ_U64(test, g_book.open, 1);
        refused(test, &fact, ASKBOOK_MAY_NOT);
    }
}

static void t_without_a_project_there_is_no_team(ctest_t *test) {
    askbook_fact fact = kit_word(FIRST, ASKBOOK_YES);
    begin_for(ASKBOOK_LIVE_ONLY_FOR_YOU, 0);
    fact.person = KIT_OTHER;
    fact.team = true;
    refused(test, &fact, ASKBOOK_MAY_NOT);
    fact.person = KIT_PERSON;
    CHECK_EQ_U64(test, askbook_apply(&g_book, &fact), ASKBOOK_APPLIED);
}

static void t_any_person_of_the_team_answers_a_version_for_all_users(ctest_t *test) {
    askbook_fact fact = kit_word(FIRST, ASKBOOK_YES);
    begin(ASKBOOK_VERSION_FOR_ALL);
    refused(test, &fact, ASKBOOK_MAY_NOT);
    fact.person = KIT_OTHER;
    fact.owner = true;
    refused(test, &fact, ASKBOOK_MAY_NOT);
    fact.owner = false;
    fact.team = true;
    CHECK_EQ_U64(test, askbook_apply(&g_book, &fact), ASKBOOK_APPLIED);
    CHECK_EQ_U64(test, kit_settled(&g_book, FIRST)->person, KIT_OTHER);
}

static void t_an_answer_about_an_older_paper_does_not_count(ctest_t *test) {
    static const askbook_answer words[] = {ASKBOOK_YES, ASKBOOK_SEND_BACK, ASKBOOK_QUESTION_BACK, ASKBOOK_LATER};
    askbook_fact fact = kit_word(FIRST, ASKBOOK_YES);
    begin(ASKBOOK_VERSION_FOR_ALL);
    CHECK_EQ_U64(test, kit_newer(&g_book, FIRST, KIT_NEWER), ASKBOOK_APPLIED);
    memcpy(&g_before, &g_book, sizeof g_before);
    fact.team = true;
    for (uint32_t index = 0; index < sizeof words / sizeof words[0]; index++) {
        fact.answer = words[index];
        fact.time_s = LATE_S;
        refused(test, &fact, ASKBOOK_OTHER_PAPER);
    }
    fact.answer = ASKBOOK_YES;
    fact.seen[ASKBOOK_HASH_BYTES - 1] = KIT_NEWER;
    CHECK_EQ_U64(test, askbook_apply(&g_book, &fact), ASKBOOK_APPLIED);
}

static void t_a_newer_paper_does_not_move_the_time(ctest_t *test) {
    askbook_fact empty = {.kind = ASKBOOK_NEWER_PAPER};
    begin(ASKBOOK_CHOOSE);
    empty.ask = kit_key(FIRST);
    refused(test, &empty, ASKBOOK_INCOMPLETE);
    CHECK_EQ_U64(test, kit_newer(&g_book, FIRST + 1, KIT_NEWER), ASKBOOK_NO_SUCH_ASK);
    CHECK_EQ_U64(test, kit_newer(&g_book, FIRST, KIT_NEWER), ASKBOOK_APPLIED);
    CHECK_EQ_U64(test, kit_silent(&g_book, FIRST, DUE_S), ASKBOOK_APPLIED);
}

static void t_only_an_answer_that_was_asked_for_counts(ctest_t *test) {
    askbook_fact fact = kit_word(FIRST, ASKBOOK_YES);
    begin(ASKBOOK_CHOOSE);
    refused(test, &fact, ASKBOOK_NO_SUCH_CHOICE);
    fact.answer = ASKBOOK_NO_ANSWER;
    refused(test, &fact, ASKBOOK_NO_SUCH_CHOICE);
    fact.answer = ASKBOOK_CHOICE;
    refused(test, &fact, ASKBOOK_NO_SUCH_CHOICE);
    fact.choice = KIT_CHOICES + 1;
    refused(test, &fact, ASKBOOK_NO_SUCH_CHOICE);
    fact.choice = KIT_CHOICES;
    CHECK_EQ_U64(test, askbook_apply(&g_book, &fact), ASKBOOK_APPLIED);
    CHECK_EQ_U64(test, kit_settled(&g_book, FIRST)->choice, KIT_CHOICES);
    begin(ASKBOOK_APPROVE);
    refused(test, &fact, ASKBOOK_NO_SUCH_CHOICE);
    fact.answer = ASKBOOK_SEND_BACK;
    CHECK_EQ_U64(test, askbook_apply(&g_book, &fact), ASKBOOK_APPLIED);
    CHECK_EQ_U64(test, kit_settled(&g_book, FIRST)->choice, 0);
}

static void t_two_answers_settle_once(ctest_t *test) {
    askbook_fact second = kit_word(FIRST, ASKBOOK_SEND_BACK);
    begin(ASKBOOK_APPROVE);
    CHECK_EQ_U64(test, kit_say(&g_book, FIRST, ASKBOOK_YES), ASKBOOK_APPLIED);
    memcpy(&g_before, &g_book, sizeof g_before);
    refused(test, &second, ASKBOOK_ALREADY_SETTLED);
    second.answer = ASKBOOK_LATER;
    refused(test, &second, ASKBOOK_ALREADY_SETTLED);
    second.answer = ASKBOOK_SEND_BACK;
    second.kind = ASKBOOK_OVERRULED;
    refused(test, &second, ASKBOOK_ALREADY_SETTLED);
    CHECK_EQ_U64(test, kit_newer(&g_book, FIRST, KIT_NEWER), ASKBOOK_ALREADY_SETTLED);
    CHECK_EQ_U64(test, g_book.settlements, 1);
}

static void t_an_answer_to_an_unknown_ask(ctest_t *test) {
    askbook_fact fact = kit_word(FIRST + 1, ASKBOOK_YES);
    begin(ASKBOOK_APPROVE);
    refused(test, &fact, ASKBOOK_NO_SUCH_ASK);
    fact.ask = kit_key(FIRST);
    fact.ask.epoch++;
    refused(test, &fact, ASKBOOK_NO_SUCH_ASK);
    fact.ask = kit_key(FIRST);
    fact.ask.cluster++;
    refused(test, &fact, ASKBOOK_NO_SUCH_ASK);
}

CTEST_SUITE("askbook_answer",
            {"yes_and_send_back_settle", t_yes_and_send_back_settle},
            {"a_question_back_leaves_it_open", t_a_question_back_leaves_it_open},
            {"only_the_person_or_an_owner_answers", t_only_the_person_or_an_owner_answers},
            {"a_team_settles_live_only_for_you", t_a_team_settles_live_only_for_you},
            {"a_team_settles_no_kind_but_the_two_of_a_version", t_a_team_settles_no_kind_but_the_two_of_a_version},
            {"without_a_project_there_is_no_team", t_without_a_project_there_is_no_team},
            {"any_person_of_the_team_answers_a_version_for_all_users", t_any_person_of_the_team_answers_a_version_for_all_users},
            {"an_answer_about_an_older_paper_does_not_count", t_an_answer_about_an_older_paper_does_not_count},
            {"a_newer_paper_does_not_move_the_time", t_a_newer_paper_does_not_move_the_time},
            {"only_an_answer_that_was_asked_for_counts", t_only_an_answer_that_was_asked_for_counts},
            {"two_answers_settle_once", t_two_answers_settle_once},
            {"an_answer_to_an_unknown_ask", t_an_answer_to_an_unknown_ask})
