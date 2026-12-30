#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/askbook/askbook.h"
#include "lib/ds/askbook/tests/askbook_grant_kit.h"
#include "lib/ds/askbook/tests/askbook_kit.h"

enum { FIRST = 1, SECOND, THIRD, FOURTH, FIFTH, SIXTH, DUE_S = KIT_START_S + KIT_MINUTES * ASKBOOK_MINUTE_S };

static askbook g_book;
static askbook_fact g_fact;

static void build_mixed(ctest_t *test) {
    askbook_giving *giving = askbook_grant_kit_giving(ASKBOOK_GRANT_KIT_NUMBER, ASKBOOK_START_THIS);
    askbook_question question = askbook_grant_kit_question(SECOND, ASKBOOK_START_THIS, ASKBOOK_MAY_STAND);
    memset(&g_book, 0, sizeof g_book);
    CHECK_EQ_U64(test, askbook_kit_ask_kind(&g_book, FIRST, ASKBOOK_CHOOSE), ASKBOOK_APPLIED);
    g_fact = kit_decision(FIRST, 1);
    CHECK_EQ_U64(test, askbook_apply(&g_book, &g_fact), ASKBOOK_APPLIED);
    giving->grant.over = ASKBOOK_ALL_PROJECTS;
    giving->grant.project = 0;
    CHECK_EQ_U64(test, askbook_give(&g_book, giving), ASKBOOK_APPLIED);
    CHECK_EQ_U64(test, askbook_grant_kit_ask_at(&g_book, &question, KIT_START_S), ASKBOOK_APPLIED);
    CHECK_EQ_U64(test, askbook_kit_ask_kind(&g_book, THIRD, ASKBOOK_CONFIRM_EXAMPLES), ASKBOOK_APPLIED);
    CHECK_EQ_U64(test, kit_silent(&g_book, THIRD, DUE_S), ASKBOOK_APPLIED);
    CHECK_EQ_U64(test, askbook_kit_ask_kind(&g_book, FOURTH, ASKBOOK_CONFIRM_EXAMPLES), ASKBOOK_APPLIED);
    CHECK_EQ_U64(test, kit_say(&g_book, FOURTH, ASKBOOK_YES), ASKBOOK_APPLIED);
    CHECK_EQ_U64(test, askbook_kit_ask_kind(&g_book, FIFTH, ASKBOOK_APPROVE), ASKBOOK_APPLIED);
    g_fact = (askbook_fact){.kind = ASKBOOK_WITHDRAWN, .asker = KIT_ASKER, .time_s = KIT_START_S, .ask = kit_key(FIFTH)};
    CHECK_EQ_U64(test, askbook_apply(&g_book, &g_fact), ASKBOOK_APPLIED);
}

static const askbook_ask *next_alone(ctest_t *test, uint64_t since_s, uint64_t after, uint64_t seq) {
    const askbook_ask *ask = askbook_alone(&g_book, since_s, after);
    CHECK(test, ask != NULL);
    CHECK_EQ_U64(test, ask->question.ask.seq, seq);
    return ask;
}

static void t_alone_lists_silence_agents_and_standing_yeses(ctest_t *test) {
    askbook_paper paper = kit_paper(KIT_DECISION);
    const askbook_ask *ask;
    build_mixed(test);
    ask = next_alone(test, KIT_START_S, 0, FIRST);
    CHECK_EQ_MEM(test, &ask->settled.decision, sizeof paper, &paper, sizeof paper);
    ask = next_alone(test, KIT_START_S, ask->settled.number, SECOND);
    CHECK_EQ_U64(test, ask->settled.grant, ASKBOOK_GRANT_KIT_NUMBER);
    ask = next_alone(test, KIT_START_S, ask->settled.number, THIRD);
    CHECK(test, askbook_alone(&g_book, KIT_START_S, ask->settled.number) == NULL);
    next_alone(test, KIT_START_S + 1, 0, THIRD);
    next_alone(test, DUE_S, 0, THIRD);
    CHECK(test, askbook_alone(&g_book, DUE_S + 1, 0) == NULL);
}

static void t_what_a_person_overrules_leaves_the_list(ctest_t *test) {
    const askbook_ask *ask;
    build_mixed(test);
    g_fact = kit_word(SECOND, ASKBOOK_SEND_BACK);
    g_fact.kind = ASKBOOK_OVERRULED;
    CHECK_EQ_U64(test, askbook_apply(&g_book, &g_fact), ASKBOOK_APPLIED);
    CHECK_EQ_U64(test, kit_settled(&g_book, SECOND)->overruled, ASKBOOK_BY_STANDING_YES);
    CHECK_EQ_U64(test, kit_settled(&g_book, SECOND)->grant, ASKBOOK_GRANT_KIT_NUMBER);
    ask = askbook_alone(&g_book, KIT_START_S, 0);
    CHECK(test, ask != NULL && ask->question.ask.seq == FIRST);
    ask = askbook_alone(&g_book, KIT_START_S, ask->settled.number);
    CHECK(test, ask != NULL && ask->question.ask.seq == THIRD);
    CHECK(test, askbook_alone(&g_book, KIT_START_S, ask->settled.number) == NULL);
}

static void t_the_limit_stands_in_the_list_too(ctest_t *test) {
    const askbook_ask *ask;
    memset(&g_book, 0, sizeof g_book);
    for (uint64_t seq = FIRST; seq <= SIXTH; seq++) {
        askbook_question question = kit_choice(seq, KIT_PERSON);
        CHECK_EQ_U64(test, askbook_grant_kit_ask_at(&g_book, &question, KIT_START_S), ASKBOOK_APPLIED);
    }
    ask = askbook_alone(&g_book, KIT_START_S, 0);
    CHECK(test, ask != NULL && ask->question.ask.seq == SIXTH);
    CHECK_EQ_U64(test, ask->settled.how, ASKBOOK_BY_LIMIT);
    CHECK(test, askbook_alone(&g_book, KIT_START_S, ask->settled.number) == NULL);
}

static void t_what_lasts_has_no_way_back(ctest_t *test) {
    static askbook_question question;
    askbook_key first = kit_key(FIRST);
    askbook_key second = kit_key(SECOND);
    askbook_key third = kit_key(THIRD);
    question = askbook_grant_kit_question(SECOND, ASKBOOK_VERSION_FOR_ALL, ASKBOOK_MAY_STAND);
    memset(&g_book, 0, sizeof g_book);
    CHECK_EQ_U64(test, askbook_kit_ask_kind(&g_book, FIRST, ASKBOOK_CHOOSE), ASKBOOK_APPLIED);
    g_fact = kit_decision(FIRST, 1);
    CHECK_EQ_U64(test, askbook_apply(&g_book, &g_fact), ASKBOOK_APPLIED);
    CHECK_EQ_U64(test, askbook_give(&g_book, askbook_grant_kit_giving(900, ASKBOOK_VERSION_FOR_ALL)), ASKBOOK_APPLIED);
    CHECK_EQ_U64(test, askbook_grant_kit_ask_at(&g_book, &question, KIT_START_S), ASKBOOK_APPLIED);
    CHECK_EQ_U64(test, askbook_kit_ask_kind(&g_book, THIRD, ASKBOOK_CHOOSE), ASKBOOK_APPLIED);
    CHECK(test, !askbook_has_way_back(askbook_find(&g_book, &second)));
    CHECK(test, askbook_has_way_back(askbook_find(&g_book, &first)));
    CHECK(test, !askbook_has_way_back(askbook_find(&g_book, &third)));
}

CTEST_SUITE("askbook_alone",
            {"alone_lists_silence_agents_and_standing_yeses", t_alone_lists_silence_agents_and_standing_yeses},
            {"what_a_person_overrules_leaves_the_list", t_what_a_person_overrules_leaves_the_list},
            {"the_limit_stands_in_the_list_too", t_the_limit_stands_in_the_list_too},
            {"what_lasts_has_no_way_back", t_what_lasts_has_no_way_back})
