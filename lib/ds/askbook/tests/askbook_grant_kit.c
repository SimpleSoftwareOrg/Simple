#include "lib/ds/askbook/tests/askbook_grant_kit.h"

#include <string.h>

static askbook_giving g_giving;
static askbook_fact g_fact;

askbook_giving *askbook_grant_kit_giving(uint64_t number, askbook_kind kind) {
    static const char words[] = "yes to new versions";
    memset(&g_giving, 0, sizeof g_giving);
    g_giving.time_s = KIT_START_S;
    g_giving.owner = true;
    g_giving.grant.number = number;
    g_giving.grant.act = ASKBOOK_GRANT_KIT_ACT;
    g_giving.grant.until_s = ASKBOOK_GRANT_KIT_UNTIL_S;
    g_giving.grant.person = KIT_OWNER;
    g_giving.grant.project = KIT_PROJECT;
    g_giving.grant.kind = kind;
    g_giving.grant.over = ASKBOOK_ONE_PROJECT;
    g_giving.grant.times = ASKBOOK_GRANT_KIT_TIMES;
    g_giving.grant.words_length = ASKBOOK_GRANT_KIT_WORDS_LEN;
    memcpy(g_giving.grant.words, words, ASKBOOK_GRANT_KIT_WORDS_LEN);
    return &g_giving;
}

askbook_question askbook_grant_kit_question(uint64_t seq, askbook_kind kind, askbook_standing standing) {
    askbook_question question = askbook_kit_question(seq, kind);
    question.project = KIT_PROJECT;
    question.standing = standing;
    if (kind == ASKBOOK_VERSION_FOR_ALL) question.why = ASKBOOK_PLAN_ASKS;
    return question;
}

askbook_rc askbook_grant_kit_ask_at(askbook *book, const askbook_question *question, uint64_t time_s) {
    memset(&g_fact, 0, sizeof g_fact);
    g_fact.kind = ASKBOOK_ASKED;
    g_fact.question = *question;
    g_fact.time_s = time_s;
    return askbook_apply(book, &g_fact);
}

askbook_rc askbook_grant_kit_back(askbook *book, uint64_t number, uint32_t person, uint64_t time_s) {
    askbook_grant_back fact = {.number = number, .person = person, .owner = false, .time_s = time_s};
    return askbook_take_grant_back(book, &fact);
}

askbook_rc askbook_grant_kit_back_owner(askbook *book, uint64_t number, uint32_t person, uint64_t time_s) {
    askbook_grant_back fact = {.number = number, .person = person, .owner = true, .time_s = time_s};
    return askbook_take_grant_back(book, &fact);
}

askbook_how askbook_grant_kit_how(const askbook *book, uint64_t seq) {
    return kit_settled(book, seq)->how;
}
