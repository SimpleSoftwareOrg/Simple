#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/askbook/askbook.h"
#include "lib/ds/askbook/tests/askbook_grant_kit.h"
#include "lib/ds/askbook/tests/askbook_kit.h"

enum {
    FIRST = 1,
    SECOND,
    DUE_S = KIT_START_S + KIT_MINUTES * ASKBOOK_MINUTE_S,
    ASK_BACK_S = KIT_START_S + 600,
    REPLY_S = KIT_START_S + 1200,
    REPLAY_DUE_S = REPLY_S + KIT_MINUTES * ASKBOOK_MINUTE_S
};

static askbook g_book;
static askbook g_before;
static askbook_fact g_fact;

static void begin(void) {
    memset(&g_book, 0, sizeof g_book);
    memset(&g_before, 0, sizeof g_before);
}

static void refused_fact(ctest_t *test, const askbook_fact *fact, askbook_rc wanted) {
    memcpy(&g_before, &g_book, sizeof g_before);
    CHECK_EQ_U64(test, askbook_apply(&g_book, fact), wanted);
    CHECK_EQ_MEM(test, &g_book, sizeof g_book, &g_before, sizeof g_before);
}

static void check_own_kind(ctest_t *test, askbook_kind kind) {
    begin();
    CHECK_EQ_U64(test, askbook_kit_ask_kind(&g_book, FIRST, kind), ASKBOOK_APPLIED);
    g_fact = kit_word(FIRST, ASKBOOK_OWN_WORDS);
    g_fact.team = true;
    if (kind == ASKBOOK_CHOOSE) {
        CHECK_EQ_U64(test, askbook_apply(&g_book, &g_fact), ASKBOOK_APPLIED);
        CHECK_EQ_U64(test, kit_settled(&g_book, FIRST)->answer, ASKBOOK_OWN_WORDS);
        CHECK_EQ_U64(test, kit_settled(&g_book, FIRST)->choice, 0);
        return;
    }
    refused_fact(test, &g_fact, ASKBOOK_NO_OWN_WORDS);
    CHECK_EQ_U64(test, askbook_grant_kit_how(&g_book, FIRST), ASKBOOK_STANDS_OPEN);
}

static void check_own_edges(ctest_t *test) {
    askbook_question fault = askbook_kit_question(FIRST, ASKBOOK_CHOOSE);
    fault.asker = ASKBOOK_FAULTS;
    fault.undo = ASKBOOK_LASTS;
    fault.choices = 0;
    fault.recommended = 0;
    begin();
    CHECK_EQ_U64(test, askbook_kit_ask(&g_book, &fault), ASKBOOK_APPLIED);
    g_fact = kit_word(FIRST, ASKBOOK_OWN_WORDS);
    refused_fact(test, &g_fact, ASKBOOK_NO_OWN_WORDS);
    begin();
    CHECK_EQ_U64(test, askbook_kit_ask_kind(&g_book, FIRST, ASKBOOK_CHOOSE), ASKBOOK_APPLIED);
    g_fact = kit_decision(FIRST, 0);
    g_fact.answer = ASKBOOK_OWN_WORDS;
    refused_fact(test, &g_fact, ASKBOOK_NO_OWN_WORDS);
    CHECK_EQ_U64(test, kit_silent(&g_book, FIRST, DUE_S), ASKBOOK_APPLIED);
    g_fact = kit_word(FIRST, ASKBOOK_OWN_WORDS);
    g_fact.kind = ASKBOOK_OVERRULED;
    CHECK_EQ_U64(test, askbook_apply(&g_book, &g_fact), ASKBOOK_APPLIED);
    CHECK_EQ_U64(test, kit_settled(&g_book, FIRST)->answer, ASKBOOK_OWN_WORDS);
    CHECK_EQ_U64(test, kit_settled(&g_book, FIRST)->choice, 0);
}

static void t_an_own_answer_settles_only_a_choice(ctest_t *test) {
    for (uint32_t kind = ASKBOOK_CONFIRM_EXAMPLES; kind <= ASKBOOK_PUBLIC_TEXT; kind++) {
        check_own_kind(test, (askbook_kind)kind);
    }
    check_own_edges(test);
}

static askbook_question named_question(uint64_t seq) {
    askbook_question question = askbook_grant_kit_question(seq, ASKBOOK_START_THIS, ASKBOOK_NOT_SAID);
    question.own = 1;
    question.about_kind = 2;
    question.about = 5;
    question.about_part = 4;
    return question;
}

static void check_other_parts(ctest_t *test) {
    askbook_question part = named_question(6);
    part.about_kind = 3;
    CHECK_EQ_U64(test, askbook_kit_ask(&g_book, &part), ASKBOOK_APPLIED);
    part = named_question(7);
    part.about = 6;
    CHECK_EQ_U64(test, askbook_kit_ask(&g_book, &part), ASKBOOK_APPLIED);
    part = named_question(8);
    part.about_part = 5;
    CHECK_EQ_U64(test, askbook_kit_ask(&g_book, &part), ASKBOOK_APPLIED);
    part = named_question(9);
    part.own = 2;
    CHECK_EQ_U64(test, askbook_kit_ask(&g_book, &part), ASKBOOK_APPLIED);
}

static void t_the_same_question_in_two_projects_is_two(ctest_t *test) {
    static askbook_question part;
    part = named_question(FIRST);
    begin();
    CHECK_EQ_U64(test, askbook_kit_ask(&g_book, &part), ASKBOOK_APPLIED);
    part = named_question(SECOND);
    memcpy(&g_before, &g_book, sizeof g_before);
    CHECK_EQ_U64(test, askbook_kit_ask(&g_book, &part), ASKBOOK_SAME_QUESTION);
    CHECK_EQ_MEM(test, &g_book, sizeof g_book, &g_before, sizeof g_before);
    CHECK(test, askbook_named(&g_book, &part) == &g_book.asks[0]);
    part = named_question(3);
    part.project = KIT_PROJECT + 1;
    CHECK_EQ_U64(test, askbook_kit_ask(&g_book, &part), ASKBOOK_APPLIED);
    part = named_question(4);
    part.asker = KIT_ASKER + 1;
    CHECK_EQ_U64(test, askbook_kit_ask(&g_book, &part), ASKBOOK_APPLIED);
    part = named_question(5);
    part.item = kit_key(KIT_ITEM + 1);
    CHECK_EQ_U64(test, askbook_kit_ask(&g_book, &part), ASKBOOK_APPLIED);
    check_other_parts(test);
}

static void t_a_name_is_free_when_it_is_settled(ctest_t *test) {
    static askbook_question first;
    static askbook_question second;
    first = named_question(FIRST);
    second = named_question(SECOND);
    begin();
    CHECK_EQ_U64(test, askbook_kit_ask(&g_book, &first), ASKBOOK_APPLIED);
    CHECK_EQ_U64(test, kit_say(&g_book, FIRST, ASKBOOK_YES), ASKBOOK_APPLIED);
    CHECK_EQ_U64(test, askbook_kit_ask(&g_book, &second), ASKBOOK_APPLIED);
    g_fact = kit_take_back(FIRST, KIT_PERSON);
    refused_fact(test, &g_fact, ASKBOOK_SAME_QUESTION);
    begin();
    first.own = 0;
    second.own = 0;
    CHECK_EQ_U64(test, askbook_kit_ask(&g_book, &first), ASKBOOK_APPLIED);
    CHECK_EQ_U64(test, askbook_kit_ask(&g_book, &second), ASKBOOK_APPLIED);
    CHECK_EQ_U64(test, g_book.open, 2);
}

static void t_what_cannot_be_undone_is_not_overruled(ctest_t *test) {
    askbook_question question = askbook_grant_kit_question(FIRST, ASKBOOK_VERSION_FOR_ALL, ASKBOOK_MAY_STAND);
    begin();
    CHECK_EQ_U64(test, askbook_give(&g_book, askbook_grant_kit_giving(900, ASKBOOK_VERSION_FOR_ALL)), ASKBOOK_APPLIED);
    CHECK_EQ_U64(test, askbook_grant_kit_ask_at(&g_book, &question, KIT_START_S), ASKBOOK_APPLIED);
    CHECK_EQ_U64(test, askbook_grant_kit_how(&g_book, FIRST), ASKBOOK_BY_STANDING_YES);
    g_fact = kit_word(FIRST, ASKBOOK_SEND_BACK);
    g_fact.kind = ASKBOOK_OVERRULED;
    refused_fact(test, &g_fact, ASKBOOK_MAY_NOT);
    g_fact.team = true;
    refused_fact(test, &g_fact, ASKBOOK_CANNOT_BE_UNDONE);
    CHECK_EQ_U64(test, kit_newer(&g_book, FIRST, KIT_NEWER), ASKBOOK_ALREADY_SETTLED);
}

static askbook_rc send_reply(uint64_t time_s) {
    g_fact = (askbook_fact){.kind = ASKBOOK_REPLIED, .ask = kit_key(FIRST), .time_s = time_s};
    return askbook_apply(&g_book, &g_fact);
}

static void t_the_time_starts_anew_with_the_reply(ctest_t *test) {
    begin();
    CHECK_EQ_U64(test, askbook_kit_ask_kind(&g_book, FIRST, ASKBOOK_CONFIRM_EXAMPLES), ASKBOOK_APPLIED);
    CHECK_EQ_U64(test, send_reply(ASK_BACK_S), ASKBOOK_NO_QUESTION_BACK);
    g_fact = kit_word(FIRST, ASKBOOK_QUESTION_BACK);
    g_fact.time_s = ASK_BACK_S;
    CHECK_EQ_U64(test, askbook_apply(&g_book, &g_fact), ASKBOOK_APPLIED);
    CHECK_EQ_U64(test, send_reply(REPLY_S), ASKBOOK_APPLIED);
    CHECK_EQ_U64(test, kit_silent(&g_book, FIRST, REPLAY_DUE_S - 1), ASKBOOK_NOT_DUE);
    CHECK_EQ_U64(test, send_reply(REPLY_S + 10), ASKBOOK_NO_QUESTION_BACK);
    CHECK_EQ_U64(test, kit_silent(&g_book, FIRST, REPLAY_DUE_S), ASKBOOK_APPLIED);
    begin();
    CHECK_EQ_U64(test, askbook_kit_ask_kind(&g_book, FIRST, ASKBOOK_CONFIRM_EXAMPLES), ASKBOOK_APPLIED);
    g_fact = kit_word(FIRST, ASKBOOK_LATER);
    g_fact.time_s = REPLY_S;
    CHECK_EQ_U64(test, askbook_apply(&g_book, &g_fact), ASKBOOK_APPLIED);
    CHECK_EQ_U64(test, send_reply(REPLY_S + 10), ASKBOOK_NO_QUESTION_BACK);
}

CTEST_SUITE("askbook_name",
            {"an_own_answer_settles_only_a_choice", t_an_own_answer_settles_only_a_choice},
            {"the_same_question_in_two_projects_is_two", t_the_same_question_in_two_projects_is_two},
            {"a_name_is_free_when_it_is_settled", t_a_name_is_free_when_it_is_settled},
            {"what_cannot_be_undone_is_not_overruled", t_what_cannot_be_undone_is_not_overruled},
            {"the_time_starts_anew_with_the_reply", t_the_time_starts_anew_with_the_reply})
