#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/askbook/askbook.h"
#include "lib/ds/askbook/tests/askbook_grant_kit.h"
#include "lib/ds/askbook/tests/askbook_kit.h"

enum { FIRST = 1, SECOND, THIRD, FOURTH, FIFTH, NEXT = 5000 };

static askbook g_book;
static askbook g_before;
static askbook_ask g_saved;

static void begin(void) {
    memset(&g_book, 0, sizeof g_book);
    memset(&g_before, 0, sizeof g_before);
}

static void give_one(ctest_t *test, uint64_t num, askbook_kind kind) {
    CHECK_EQ_U64(test, askbook_give(&g_book, askbook_grant_kit_giving(num, kind)), ASKBOOK_APPLIED);
}

static void t_a_standing_yes_settles_and_names_itself(ctest_t *test) {
    askbook_question question = askbook_grant_kit_question(FIRST, ASKBOOK_VERSION_FOR_ALL, ASKBOOK_MAY_STAND);
    const askbook_settlement *settled;
    begin();
    give_one(test, ASKBOOK_GRANT_KIT_NUMBER, ASKBOOK_VERSION_FOR_ALL);
    CHECK_EQ_U64(test, askbook_grant_kit_ask_at(&g_book, &question, KIT_START_S), ASKBOOK_APPLIED);
    settled = kit_settled(&g_book, FIRST);
    CHECK_EQ_U64(test, settled->how, ASKBOOK_BY_STANDING_YES);
    CHECK_EQ_U64(test, settled->answer, ASKBOOK_YES);
    CHECK_EQ_U64(test, settled->choice, 0);
    CHECK_EQ_U64(test, settled->grant, ASKBOOK_GRANT_KIT_NUMBER);
    CHECK_EQ_U64(test, settled->person, KIT_OWNER);
    CHECK_EQ_U64(test, settled->time_s, KIT_START_S);
    CHECK_EQ_U64(test, g_book.open, 0);
    CHECK_EQ_U64(test, askbook_grant_find(&g_book, ASKBOOK_GRANT_KIT_NUMBER)->used, 1);
}

static void check_list_for(ctest_t *test, askbook_kind kind) {
    static const askbook_standing bad[] = {ASKBOOK_MAY_NOT_STAND, ASKBOOK_NOT_SAID, (askbook_standing)3};
    askbook_question question = askbook_grant_kit_question(FIRST, kind, ASKBOOK_MAY_STAND);
    begin();
    give_one(test, ASKBOOK_GRANT_KIT_NUMBER, kind);
    CHECK_EQ_U64(test, askbook_grant_kit_ask_at(&g_book, &question, KIT_START_S), ASKBOOK_APPLIED);
    CHECK_EQ_U64(test, askbook_grant_kit_how(&g_book, FIRST), ASKBOOK_BY_STANDING_YES);
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) {
        question = askbook_grant_kit_question(SECOND + index, kind, bad[index]);
        CHECK_EQ_U64(test, askbook_grant_kit_ask_at(&g_book, &question, KIT_START_S), ASKBOOK_APPLIED);
        CHECK_EQ_U64(test, askbook_grant_kit_how(&g_book, SECOND + index), ASKBOOK_STANDS_OPEN);
    }
    CHECK_EQ_U64(test, askbook_grant_find(&g_book, ASKBOOK_GRANT_KIT_NUMBER)->used, 1);
}

static void t_it_covers_only_what_the_list_allows(ctest_t *test) {
    static const askbook_kind kinds[] = {ASKBOOK_VERSION_FOR_ALL, ASKBOOK_DELETE_FOR_GOOD, ASKBOOK_KEY_RIGHT_MACHINE,
                                         ASKBOOK_PUBLIC_TEXT};
    for (size_t index = 0; index < sizeof kinds / sizeof kinds[0]; index++) check_list_for(test, kinds[index]);
}

static void t_what_can_be_undone_is_always_covered(ctest_t *test) {
    askbook_question question = askbook_grant_kit_question(FIRST, ASKBOOK_START_THIS, ASKBOOK_MAY_NOT_STAND);
    begin();
    give_one(test, 900, ASKBOOK_START_THIS);
    give_one(test, 901, ASKBOOK_CHOOSE);
    CHECK_EQ_U64(test, askbook_grant_kit_ask_at(&g_book, &question, KIT_START_S), ASKBOOK_APPLIED);
    CHECK_EQ_U64(test, kit_settled(&g_book, FIRST)->answer, ASKBOOK_YES);
    question = askbook_grant_kit_question(SECOND, ASKBOOK_CHOOSE, ASKBOOK_NOT_SAID);
    question.undo = ASKBOOK_LASTS;
    CHECK_EQ_U64(test, askbook_grant_kit_ask_at(&g_book, &question, KIT_START_S), ASKBOOK_APPLIED);
    CHECK_EQ_U64(test, askbook_grant_kit_how(&g_book, SECOND), ASKBOOK_STANDS_OPEN);
    question = askbook_grant_kit_question(THIRD, ASKBOOK_CHOOSE, ASKBOOK_MAY_STAND);
    question.undo = ASKBOOK_LASTS;
    CHECK_EQ_U64(test, askbook_grant_kit_ask_at(&g_book, &question, KIT_START_S), ASKBOOK_APPLIED);
    CHECK_EQ_U64(test, kit_settled(&g_book, THIRD)->answer, ASKBOOK_CHOICE);
    CHECK_EQ_U64(test, kit_settled(&g_book, THIRD)->choice, KIT_RECOMMENDED);
    question = askbook_grant_kit_question(FOURTH, ASKBOOK_CHOOSE, ASKBOOK_MAY_STAND);
    question.undo = ASKBOOK_LASTS;
    question.recommended = 0;
    CHECK_EQ_U64(test, askbook_grant_kit_ask_at(&g_book, &question, KIT_START_S), ASKBOOK_APPLIED);
    CHECK_EQ_U64(test, askbook_grant_kit_how(&g_book, FOURTH), ASKBOOK_STANDS_OPEN);
}

static void check_never(ctest_t *test, askbook_kind kind, const char *words) {
    askbook_giving *fact = askbook_grant_kit_giving(900, kind);
    askbook_question question = askbook_grant_kit_question(FIRST, kind, ASKBOOK_MAY_STAND);
    begin();
    memcpy(&g_before, &g_book, sizeof g_before);
    CHECK_EQ_U64(test, askbook_give(&g_book, fact), ASKBOOK_NEVER_COVERED);
    CHECK_EQ_MEM(test, &g_book, sizeof g_book, &g_before, sizeof g_before);
    fact = askbook_grant_kit_giving(900, ASKBOOK_VERSION_FOR_ALL);
    if (words != NULL) {
        size_t len = strlen(words);
        memset(fact->grant.words, 0, sizeof fact->grant.words);
        memcpy(fact->grant.words, words, len);
        fact->grant.words_length = (uint32_t)len;
    }
    CHECK_EQ_U64(test, askbook_give(&g_book, fact), ASKBOOK_APPLIED);
    CHECK_EQ_U64(test, askbook_grant_kit_ask_at(&g_book, &question, KIT_START_S), ASKBOOK_APPLIED);
    CHECK_EQ_U64(test, askbook_grant_kit_how(&g_book, FIRST), ASKBOOK_STANDS_OPEN);
    CHECK_EQ_U64(test, askbook_grant_find(&g_book, 900)->used, 0);
}

static void t_r3_it_never_approves(ctest_t *test) {
    check_never(test, ASKBOOK_APPROVE, NULL);
}

static void t_it_never_says_to_more_people(ctest_t *test) {
    check_never(test, ASKBOOK_LIVE_ONLY_FOR_YOU, NULL);
}

static void t_it_never_moves_a_limit_for_money(ctest_t *test) {
    check_never(test, ASKBOOK_MONEY, "up to 5000 dollars");
}

static void t_it_ends_on_its_day_and_after_its_last_use(ctest_t *test) {
    askbook_giving *fact = askbook_grant_kit_giving(900, ASKBOOK_VERSION_FOR_ALL);
    askbook_question question = askbook_grant_kit_question(FIRST, ASKBOOK_VERSION_FOR_ALL, ASKBOOK_MAY_STAND);
    begin();
    fact->grant.times = 2;
    CHECK_EQ_U64(test, askbook_give(&g_book, fact), ASKBOOK_APPLIED);
    CHECK_EQ_U64(test, askbook_grant_kit_ask_at(&g_book, &question, KIT_START_S), ASKBOOK_APPLIED);
    question.ask = kit_key(SECOND);
    CHECK_EQ_U64(test, askbook_grant_kit_ask_at(&g_book, &question, KIT_START_S), ASKBOOK_APPLIED);
    question.ask = kit_key(THIRD);
    CHECK_EQ_U64(test, askbook_grant_kit_ask_at(&g_book, &question, KIT_START_S), ASKBOOK_APPLIED);
    CHECK_EQ_U64(test, askbook_grant_find(&g_book, 900)->used, 2);
    CHECK_EQ_U64(test, askbook_grant_find(&g_book, 900)->ended, ASKBOOK_USED_UP);
    CHECK_EQ_U64(test, askbook_grant_kit_how(&g_book, THIRD), ASKBOOK_STANDS_OPEN);
    begin();
    fact = askbook_grant_kit_giving(901, ASKBOOK_VERSION_FOR_ALL);
    fact->grant.times = UINT32_MAX;
    CHECK_EQ_U64(test, askbook_give(&g_book, fact), ASKBOOK_APPLIED);
    question.ask = kit_key(FIRST);
    CHECK_EQ_U64(test, askbook_grant_kit_ask_at(&g_book, &question, ASKBOOK_GRANT_KIT_UNTIL_S), ASKBOOK_APPLIED);
    question.ask = kit_key(SECOND);
    CHECK_EQ_U64(test, askbook_grant_kit_ask_at(&g_book, &question, ASKBOOK_GRANT_KIT_UNTIL_S + 1), ASKBOOK_APPLIED);
    CHECK_EQ_U64(test, askbook_grant_kit_how(&g_book, FIRST), ASKBOOK_BY_STANDING_YES);
    CHECK_EQ_U64(test, askbook_grant_kit_how(&g_book, SECOND), ASKBOOK_STANDS_OPEN);
    CHECK_EQ_U64(test, askbook_grant_ended(askbook_grant_find(&g_book, 901), ASKBOOK_GRANT_KIT_UNTIL_S + 1), ASKBOOK_TIME_IS_OVER);
}

static void t_taken_back_it_settles_nothing_more_and_changes_nothing_old(ctest_t *test) {
    askbook_question question = askbook_grant_kit_question(FIRST, ASKBOOK_VERSION_FOR_ALL, ASKBOOK_MAY_STAND);
    begin();
    give_one(test, 900, ASKBOOK_VERSION_FOR_ALL);
    CHECK_EQ_U64(test, askbook_grant_kit_ask_at(&g_book, &question, KIT_START_S), ASKBOOK_APPLIED);
    g_saved = g_book.asks[0];
    CHECK_EQ_U64(test, askbook_grant_kit_back(&g_book, 900, KIT_OWNER, KIT_START_S), ASKBOOK_APPLIED);
    question.ask = kit_key(SECOND);
    CHECK_EQ_U64(test, askbook_grant_kit_ask_at(&g_book, &question, KIT_START_S), ASKBOOK_APPLIED);
    CHECK_EQ_MEM(test, &g_book.asks[0], sizeof g_saved, &g_saved, sizeof g_saved);
    CHECK_EQ_U64(test, askbook_grant_kit_how(&g_book, SECOND), ASKBOOK_STANDS_OPEN);
}

static void give_scoped(ctest_t *test, uint64_t num, uint32_t project, uint32_t days) {
    askbook_giving *fact = askbook_grant_kit_giving(num, ASKBOOK_VERSION_FOR_ALL);
    fact->grant.times = 1;
    fact->grant.project = project;
    fact->grant.over = project == 0 ? ASKBOOK_ALL_PROJECTS : ASKBOOK_ONE_PROJECT;
    fact->grant.until_s = KIT_START_S + UINT64_C(1) * days * ASKBOOK_DAY_S;
    CHECK_EQ_U64(test, askbook_give(&g_book, fact), ASKBOOK_APPLIED);
}

static void t_the_narrowest_yes_is_used(ctest_t *test) {
    static const uint64_t wanted[5] = {903, 905, 902, 901, 0};
    begin();
    give_scoped(test, 901, 0, 10);
    give_scoped(test, 902, 3, 60);
    give_scoped(test, 905, 3, 30);
    give_scoped(test, 904, 4, 5);
    give_scoped(test, 903, 3, 30);
    for (uint64_t seq = FIRST; seq <= FIFTH; seq++) {
        askbook_question question = askbook_grant_kit_question(seq, ASKBOOK_VERSION_FOR_ALL, ASKBOOK_MAY_STAND);
        CHECK_EQ_U64(test, askbook_grant_kit_ask_at(&g_book, &question, KIT_START_S), ASKBOOK_APPLIED);
        CHECK_EQ_U64(test, kit_settled(&g_book, seq)->grant, wanted[seq - FIRST]);
    }
    CHECK_EQ_U64(test, askbook_grant_kit_how(&g_book, FIFTH), ASKBOOK_STANDS_OPEN);
}

static void t_it_looks_only_when_a_question_opens(ctest_t *test) {
    static askbook_question question;
    static askbook_fact word;
    static askbook_fact back;
    question = askbook_grant_kit_question(FIRST, ASKBOOK_VERSION_FOR_ALL, ASKBOOK_MAY_STAND);
    word = kit_word(SECOND, ASKBOOK_SEND_BACK);
    back = kit_take_back(SECOND, KIT_PERSON);
    begin();
    CHECK_EQ_U64(test, askbook_grant_kit_ask_at(&g_book, &question, KIT_START_S), ASKBOOK_APPLIED);
    give_one(test, 900, ASKBOOK_VERSION_FOR_ALL);
    CHECK_EQ_U64(test, askbook_grant_kit_how(&g_book, FIRST), ASKBOOK_STANDS_OPEN);
    give_one(test, 901, ASKBOOK_START_THIS);
    question = askbook_grant_kit_question(SECOND, ASKBOOK_START_THIS, ASKBOOK_MAY_STAND);
    CHECK_EQ_U64(test, askbook_grant_kit_ask_at(&g_book, &question, KIT_START_S), ASKBOOK_APPLIED);
    CHECK_EQ_U64(test, askbook_grant_kit_how(&g_book, SECOND), ASKBOOK_BY_STANDING_YES);
    word.kind = ASKBOOK_OVERRULED;
    CHECK_EQ_U64(test, askbook_apply(&g_book, &word), ASKBOOK_APPLIED);
    CHECK_EQ_U64(test, askbook_apply(&g_book, &back), ASKBOOK_APPLIED);
    CHECK_EQ_U64(test, askbook_grant_kit_how(&g_book, SECOND), ASKBOOK_STANDS_OPEN);
    CHECK_EQ_U64(test, askbook_grant_find(&g_book, 901)->used, 1);
}

static void t_it_comes_before_the_limit_and_in_a_full_book(ctest_t *test) {
    askbook_question question = askbook_grant_kit_question(NEXT, ASKBOOK_VERSION_FOR_ALL, ASKBOOK_MAY_STAND);
    askbook_giving *fact;
    begin();
    for (uint64_t seq = FIRST; seq <= ASKBOOK_OPEN_MOST; seq++) (void)askbook_kit_ask_kind(&g_book, seq, ASKBOOK_MONEY);
    give_one(test, 900, ASKBOOK_VERSION_FOR_ALL);
    CHECK_EQ_U64(test, askbook_grant_kit_ask_at(&g_book, &question, KIT_START_S), ASKBOOK_APPLIED);
    CHECK_EQ_U64(test, askbook_grant_kit_how(&g_book, NEXT), ASKBOOK_BY_STANDING_YES);
    CHECK_EQ_U64(test, g_book.open, ASKBOOK_OPEN_MOST);
    begin();
    for (uint64_t seq = FIRST; seq <= ASKBOOK_AGENT_CHOICES; seq++) {
        question = kit_choice(seq, KIT_PERSON);
        question.project = KIT_PROJECT;
        CHECK_EQ_U64(test, askbook_grant_kit_ask_at(&g_book, &question, KIT_START_S), ASKBOOK_APPLIED);
    }
    fact = askbook_grant_kit_giving(901, ASKBOOK_CHOOSE);
    fact->grant.over = ASKBOOK_ALL_PROJECTS;
    fact->grant.project = 0;
    CHECK_EQ_U64(test, askbook_give(&g_book, fact), ASKBOOK_APPLIED);
    question = kit_choice(NEXT, KIT_PERSON);
    question.project = KIT_PROJECT;
    CHECK_EQ_U64(test, askbook_grant_kit_ask_at(&g_book, &question, KIT_START_S), ASKBOOK_APPLIED);
    CHECK_EQ_U64(test, askbook_grant_kit_how(&g_book, NEXT), ASKBOOK_BY_STANDING_YES);
}

CTEST_SUITE("askbook_standing",
            {"a_standing_yes_settles_and_names_itself", t_a_standing_yes_settles_and_names_itself},
            {"it_covers_only_what_the_list_allows", t_it_covers_only_what_the_list_allows},
            {"what_can_be_undone_is_always_covered", t_what_can_be_undone_is_always_covered},
            {"r3_it_never_approves", t_r3_it_never_approves},
            {"it_never_says_to_more_people", t_it_never_says_to_more_people},
            {"it_never_moves_a_limit_for_money", t_it_never_moves_a_limit_for_money},
            {"it_ends_on_its_day_and_after_its_last_use", t_it_ends_on_its_day_and_after_its_last_use},
            {"taken_back_it_settles_nothing_more_and_changes_nothing_old",
             t_taken_back_it_settles_nothing_more_and_changes_nothing_old},
            {"the_narrowest_yes_is_used", t_the_narrowest_yes_is_used},
            {"it_looks_only_when_a_question_opens", t_it_looks_only_when_a_question_opens},
            {"it_comes_before_the_limit_and_in_a_full_book", t_it_comes_before_the_limit_and_in_a_full_book})
