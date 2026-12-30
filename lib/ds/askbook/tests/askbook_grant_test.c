#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/askbook/askbook.h"
#include "lib/ds/askbook/tests/askbook_grant_kit.h"
#include "lib/ds/askbook/tests/askbook_kit.h"

enum {
    MOST_UNTIL_S = KIT_START_S + ASKBOOK_GRANT_DAYS * ASKBOOK_DAY_S,
    BACK_OUT = 7,
    EXTRA = 65,
    SHORT_S = KIT_START_S + 10
};

static askbook g_book;
static askbook g_before;

static void begin(void) {
    memset(&g_book, 0, sizeof g_book);
    memset(&g_before, 0, sizeof g_before);
}

static void refused(ctest_t *test, const askbook_giving *fact, askbook_rc wanted) {
    memcpy(&g_before, &g_book, sizeof g_before);
    CHECK_EQ_U64(test, askbook_give(&g_book, fact), wanted);
    CHECK_EQ_MEM(test, &g_book, sizeof g_book, &g_before, sizeof g_before);
}

static void t_without_the_number_of_an_act_it_is_refused(ctest_t *test) {
    askbook_giving *fact = askbook_grant_kit_giving(ASKBOOK_GRANT_KIT_NUMBER, ASKBOOK_VERSION_FOR_ALL);
    begin();
    fact->grant.act = 0;
    refused(test, fact, ASKBOOK_NO_ACT);
}

static void t_a_user_cannot_give_one(ctest_t *test) {
    askbook_giving *fact = askbook_grant_kit_giving(ASKBOOK_GRANT_KIT_NUMBER, ASKBOOK_VERSION_FOR_ALL);
    begin();
    fact->owner = false;
    refused(test, fact, ASKBOOK_MAY_NOT);
}

static void check_bad_kinds(ctest_t *test) {
    askbook_giving *fact = askbook_grant_kit_giving(ASKBOOK_GRANT_KIT_NUMBER, ASKBOOK_NO_KIND);
    refused(test, fact, ASKBOOK_UNKNOWN_KIND);
    fact->grant.kind = (askbook_kind)(ASKBOOK_PUBLIC_TEXT + 1);
    refused(test, fact, ASKBOOK_UNKNOWN_KIND);
}

static void check_bad_scope(ctest_t *test) {
    askbook_giving *fact = askbook_grant_kit_giving(ASKBOOK_GRANT_KIT_NUMBER, ASKBOOK_VERSION_FOR_ALL);
    fact->grant.project = 0;
    refused(test, fact, ASKBOOK_INCOMPLETE);
    fact->grant.over = ASKBOOK_ALL_PROJECTS;
    fact->grant.project = KIT_PROJECT;
    refused(test, fact, ASKBOOK_INCOMPLETE);
    fact->grant.over = ASKBOOK_NO_SCOPE;
    fact->grant.project = 0;
    refused(test, fact, ASKBOOK_INCOMPLETE);
    fact->grant.over = (askbook_over)(ASKBOOK_ALL_PROJECTS + 1);
    refused(test, fact, ASKBOOK_INCOMPLETE);
}

static void t_a_standing_yes_says_all_of_it(ctest_t *test) {
    askbook_giving *fact;
    begin();
    check_bad_kinds(test);
    fact = askbook_grant_kit_giving(0, ASKBOOK_VERSION_FOR_ALL);
    refused(test, fact, ASKBOOK_INCOMPLETE);
    fact = askbook_grant_kit_giving(ASKBOOK_GRANT_KIT_NUMBER, ASKBOOK_VERSION_FOR_ALL);
    fact->grant.person = 0;
    refused(test, fact, ASKBOOK_INCOMPLETE);
    fact = askbook_grant_kit_giving(ASKBOOK_GRANT_KIT_NUMBER, ASKBOOK_VERSION_FOR_ALL);
    fact->grant.times = 0;
    refused(test, fact, ASKBOOK_INCOMPLETE);
    fact = askbook_grant_kit_giving(ASKBOOK_GRANT_KIT_NUMBER, ASKBOOK_VERSION_FOR_ALL);
    fact->grant.words_length = 0;
    refused(test, fact, ASKBOOK_INCOMPLETE);
    fact->grant.words_length = ASKBOOK_WORDS_BYTES + 1;
    refused(test, fact, ASKBOOK_INCOMPLETE);
    check_bad_scope(test);
}

static void t_it_lasts_90_days_at_most(ctest_t *test) {
    askbook_giving *fact = askbook_grant_kit_giving(ASKBOOK_GRANT_KIT_NUMBER, ASKBOOK_VERSION_FOR_ALL);
    begin();
    fact->grant.until_s = MOST_UNTIL_S;
    CHECK_EQ_U64(test, askbook_give(&g_book, fact), ASKBOOK_APPLIED);
    fact->grant.number++;
    fact->grant.until_s = MOST_UNTIL_S + 1;
    refused(test, fact, ASKBOOK_WRONG_END);
    fact->grant.until_s = KIT_START_S;
    CHECK_EQ_U64(test, askbook_give(&g_book, fact), ASKBOOK_APPLIED);
    fact->grant.number++;
    fact->grant.until_s = KIT_START_S - 1;
    refused(test, fact, ASKBOOK_WRONG_END);
}

static void fill_grants(ctest_t *test, uint64_t until_s) {
    begin();
    for (uint64_t num = 1; num <= ASKBOOK_GRANTS_MOST; num++) {
        askbook_giving *fact = askbook_grant_kit_giving(num, ASKBOOK_VERSION_FOR_ALL);
        fact->grant.until_s = until_s;
        CHECK_EQ_U64(test, askbook_give(&g_book, fact), ASKBOOK_APPLIED);
    }
}

static void t_64_hold_and_no_more(ctest_t *test) {
    askbook_giving *fact;
    fill_grants(test, ASKBOOK_GRANT_KIT_UNTIL_S);
    fact = askbook_grant_kit_giving(EXTRA, ASKBOOK_VERSION_FOR_ALL);
    refused(test, fact, ASKBOOK_GRANTS_FULL);
    CHECK_EQ_U64(test, askbook_grant_kit_back(&g_book, BACK_OUT, KIT_OWNER, KIT_START_S), ASKBOOK_APPLIED);
    CHECK_EQ_U64(test, askbook_give(&g_book, fact), ASKBOOK_APPLIED);
    CHECK(test, askbook_grant_find(&g_book, BACK_OUT) == NULL);
    CHECK(test, askbook_grant_find(&g_book, 1) != NULL);
    refused(test, fact, ASKBOOK_GRANT_KNOWN);
}

static void t_one_whose_time_is_over_makes_room(ctest_t *test) {
    askbook_giving *fact;
    fill_grants(test, SHORT_S);
    fact = askbook_grant_kit_giving(EXTRA, ASKBOOK_VERSION_FOR_ALL);
    fact->time_s = SHORT_S;
    refused(test, fact, ASKBOOK_GRANTS_FULL);
    fact->time_s = SHORT_S + 1;
    CHECK_EQ_U64(test, askbook_give(&g_book, fact), ASKBOOK_APPLIED);
    CHECK(test, askbook_grant_find(&g_book, 1) == NULL);
}

static void t_only_what_was_said_is_kept(ctest_t *test) {
    static char zeros[ASKBOOK_WORDS_BYTES - ASKBOOK_GRANT_KIT_WORDS_LEN];
    askbook_giving *fact = askbook_grant_kit_giving(ASKBOOK_GRANT_KIT_NUMBER, ASKBOOK_VERSION_FOR_ALL);
    const askbook_grant *grant;
    begin();
    fact->grant.used = 9;
    fact->grant.ended = ASKBOOK_BACK_BY_GIVER;
    fact->grant.reserved = 5;
    memset(fact->grant.words + ASKBOOK_GRANT_KIT_WORDS_LEN, 'x', sizeof zeros);
    CHECK_EQ_U64(test, askbook_give(&g_book, fact), ASKBOOK_APPLIED);
    grant = askbook_grant_find(&g_book, ASKBOOK_GRANT_KIT_NUMBER);
    CHECK(test, grant != NULL);
    CHECK_EQ_U64(test, grant->used, 0);
    CHECK_EQ_U64(test, grant->ended, ASKBOOK_GRANT_HOLDS);
    CHECK_EQ_U64(test, grant->reserved, 0);
    CHECK_EQ_MEM(test, grant->words + ASKBOOK_GRANT_KIT_WORDS_LEN, sizeof zeros, zeros, sizeof zeros);
}

static void check_back_refused(ctest_t *test, uint64_t num, uint32_t person, askbook_rc wanted) {
    memcpy(&g_before, &g_book, sizeof g_before);
    CHECK_EQ_U64(test, askbook_grant_kit_back(&g_book, num, person, KIT_START_S), wanted);
    CHECK_EQ_MEM(test, &g_book, sizeof g_book, &g_before, sizeof g_before);
}

static void t_the_giver_or_an_owner_takes_it_back(ctest_t *test) {
    begin();
    CHECK_EQ_U64(test, askbook_give(&g_book, askbook_grant_kit_giving(900, ASKBOOK_VERSION_FOR_ALL)), ASKBOOK_APPLIED);
    CHECK_EQ_U64(test, askbook_give(&g_book, askbook_grant_kit_giving(901, ASKBOOK_VERSION_FOR_ALL)), ASKBOOK_APPLIED);
    CHECK_EQ_U64(test, askbook_give(&g_book, askbook_grant_kit_giving(902, ASKBOOK_VERSION_FOR_ALL)), ASKBOOK_APPLIED);
    check_back_refused(test, 900, KIT_OTHER, ASKBOOK_MAY_NOT);
    CHECK_EQ_U64(test, askbook_grant_kit_back_owner(&g_book, 900, 0, KIT_START_S), ASKBOOK_MAY_NOT);
    CHECK_EQ_U64(test, askbook_grant_kit_back(&g_book, 900, KIT_OWNER, KIT_START_S), ASKBOOK_APPLIED);
    CHECK_EQ_U64(test, askbook_grant_find(&g_book, 900)->ended, ASKBOOK_BACK_BY_GIVER);
    check_back_refused(test, 900, KIT_OWNER, ASKBOOK_GRANT_OVER);
    CHECK_EQ_U64(test, askbook_grant_kit_back_owner(&g_book, 901, 2, KIT_START_S), ASKBOOK_APPLIED);
    CHECK_EQ_U64(test, askbook_grant_find(&g_book, 901)->ended, ASKBOOK_BACK_BY_OWNER);
    check_back_refused(test, 999, KIT_OWNER, ASKBOOK_NO_SUCH_GRANT);
    CHECK_EQ_U64(test, askbook_grant_kit_back(&g_book, 902, KIT_OWNER, ASKBOOK_GRANT_KIT_UNTIL_S + 1), ASKBOOK_GRANT_OVER);
}

CTEST_SUITE("askbook_grant",
            {"without_the_number_of_an_act_it_is_refused", t_without_the_number_of_an_act_it_is_refused},
            {"a_user_cannot_give_one", t_a_user_cannot_give_one},
            {"a_standing_yes_says_all_of_it", t_a_standing_yes_says_all_of_it},
            {"it_lasts_90_days_at_most", t_it_lasts_90_days_at_most},
            {"64_hold_and_no_more", t_64_hold_and_no_more},
            {"one_whose_time_is_over_makes_room", t_one_whose_time_is_over_makes_room},
            {"only_what_was_said_is_kept", t_only_what_was_said_is_kept},
            {"the_giver_or_an_owner_takes_it_back", t_the_giver_or_an_owner_takes_it_back})
