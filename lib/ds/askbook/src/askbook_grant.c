#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/askbook/askbook.h"
#include "lib/ds/askbook/src/askbook_internal.h"

static bool is_never_covered(askbook_kind kind) {
    return kind == ASKBOOK_APPROVE || kind == ASKBOOK_LIVE_ONLY_FOR_YOU || kind == ASKBOOK_MONEY;
}

static bool scope_fits(const askbook_grant *grant) {
    if (grant->over == ASKBOOK_ONE_PROJECT) return grant->project != 0;
    return grant->over == ASKBOOK_ALL_PROJECTS && grant->project == 0;
}

static bool is_whole(const askbook_grant *grant) {
    if (grant->number == 0 || grant->person == 0 || grant->times == 0) return false;
    return grant->words_length != 0 && grant->words_length <= ASKBOOK_WORDS_BYTES && scope_fits(grant);
}

static bool end_fits(const askbook_giving *fact) {
    uint64_t most = (uint64_t)ASKBOOK_GRANT_DAYS * ASKBOOK_DAY_S;
    return fact->grant.until_s >= fact->time_s && fact->grant.until_s - fact->time_s <= most;
}

static askbook_rc check(const askbook_giving *fact) {
    if (fact->grant.act == 0) return ASKBOOK_NO_ACT;
    if (!fact->owner) return ASKBOOK_MAY_NOT;
    if (!askbook_is_kind(fact->grant.kind)) return ASKBOOK_UNKNOWN_KIND;
    if (is_never_covered(fact->grant.kind)) return ASKBOOK_NEVER_COVERED;
    if (!is_whole(&fact->grant)) return ASKBOOK_INCOMPLETE;
    return end_fits(fact) ? ASKBOOK_APPLIED : ASKBOOK_WRONG_END;
}

askbook_grant_end askbook_grant_ended(const askbook_grant *grant, uint64_t time_s) {
    if (grant->ended != ASKBOOK_GRANT_HOLDS) return grant->ended;
    return time_s > grant->until_s ? ASKBOOK_TIME_IS_OVER : ASKBOOK_GRANT_HOLDS;
}

static bool holds(const askbook_grant *grant, uint64_t time_s) {
    return grant->number != 0 && askbook_grant_ended(grant, time_s) == ASKBOOK_GRANT_HOLDS;
}

static bool covers(const askbook_grant *grant, const askbook_question *question) {
    bool may = question->undo == ASKBOOK_CAN_BE_UNDONE || question->standing == ASKBOOK_MAY_STAND;
    bool there = grant->over == ASKBOOK_ALL_PROJECTS || grant->project == question->project;
    return may && there && grant->kind == question->kind && (question->choices == 0 || question->recommended != 0);
}

static bool is_narrower(const askbook_grant *left, const askbook_grant *right) {
    if (left->over != right->over) return left->over == ASKBOOK_ONE_PROJECT;
    return left->until_s != right->until_s ? left->until_s < right->until_s : left->number < right->number;
}

static askbook_grant *grant_row(askbook *book, uint64_t number) {
    if (number == 0) return NULL;
    for (uint32_t index = 0; index < ASKBOOK_GRANTS_MOST; index++) {
        if (book->grants[index].number == number) return &book->grants[index];
    }
    return NULL;
}

const askbook_grant *askbook_grant_find(const askbook *book, uint64_t number) {
    if (number == 0) return NULL;
    for (uint32_t index = 0; index < ASKBOOK_GRANTS_MOST; index++) {
        if (book->grants[index].number == number) return &book->grants[index];
    }
    return NULL;
}

static askbook_grant *place_for(askbook *book, uint64_t time_s) {
    askbook_grant *place = NULL;
    for (uint32_t index = 0; index < ASKBOOK_GRANTS_MOST; index++) {
        askbook_grant *grant = &book->grants[index];
        if (holds(grant, time_s)) continue;
        if (place == NULL || grant->number < place->number) place = grant;
    }
    return place;
}

askbook_grant *askbook_narrowest(askbook *book, const askbook_question *question, uint64_t time_s) {
    askbook_grant *best = NULL;
    for (uint32_t index = 0; index < ASKBOOK_GRANTS_MOST; index++) {
        askbook_grant *grant = &book->grants[index];
        if (!holds(grant, time_s) || !covers(grant, question)) continue;
        if (best == NULL || is_narrower(grant, best)) best = grant;
    }
    return best;
}

void askbook_use(askbook *book, askbook_ask *ask, askbook_grant *grant) {
    askbook_settlement settlement = {.time_s = ask->asked_s, .grant = grant->number, .how = ASKBOOK_BY_STANDING_YES};
    settlement.person = grant->person;
    settlement.choice = ask->question.recommended;
    settlement.answer = settlement.choice == 0 ? ASKBOOK_YES : ASKBOOK_CHOICE;
    askbook_settle(book, ask, &settlement);
    grant->used++;
    if (grant->used == grant->times) grant->ended = ASKBOOK_USED_UP;
}

askbook_rc askbook_give(askbook *book, const askbook_giving *fact) {
    askbook_rc rc = check(fact);
    askbook_grant *place;
    if (rc != ASKBOOK_APPLIED) return rc;
    if (askbook_grant_find(book, fact->grant.number) != NULL) return ASKBOOK_GRANT_KNOWN;
    place = place_for(book, fact->time_s);
    if (place == NULL) return ASKBOOK_GRANTS_FULL;
    *place = fact->grant;
    place->used = 0;
    place->ended = ASKBOOK_GRANT_HOLDS;
    place->reserved = 0;
    memset(place->words + place->words_length, 0, ASKBOOK_WORDS_BYTES - place->words_length);
    return ASKBOOK_APPLIED;
}

askbook_rc askbook_take_grant_back(askbook *book, const askbook_grant_back *fact) {
    askbook_grant *grant = grant_row(book, fact->number);
    if (grant == NULL) return ASKBOOK_NO_SUCH_GRANT;
    if (fact->person == 0 || (fact->person != grant->person && !fact->owner)) return ASKBOOK_MAY_NOT;
    if (askbook_grant_ended(grant, fact->time_s) != ASKBOOK_GRANT_HOLDS) return ASKBOOK_GRANT_OVER;
    grant->ended = fact->person == grant->person ? ASKBOOK_BACK_BY_GIVER : ASKBOOK_BACK_BY_OWNER;
    return ASKBOOK_APPLIED;
}
