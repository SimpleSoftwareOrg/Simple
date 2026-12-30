#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/ds/askbook/askbook.h"
#include "lib/ds/askbook/src/askbook_internal.h"

typedef enum { NO_ENDING = 0, GOES_ON, WAITS, NEVER_UNDONE } ending;

static const ending endings[] = {
    [ASKBOOK_CONFIRM_EXAMPLES] = GOES_ON,
    [ASKBOOK_LOOK_AT_MOCKUPS] = GOES_ON,
    [ASKBOOK_LIVE_ONLY_FOR_YOU] = WAITS,
    [ASKBOOK_APPROVE] = WAITS,
    [ASKBOOK_CHOOSE] = GOES_ON,
    [ASKBOOK_START_THIS] = GOES_ON,
    [ASKBOOK_PRIORITY] = GOES_ON,
    [ASKBOOK_MONEY] = NEVER_UNDONE,
    [ASKBOOK_VERSION_FOR_ALL] = NEVER_UNDONE,
    [ASKBOOK_DELETE_FOR_GOOD] = NEVER_UNDONE,
    [ASKBOOK_KEY_RIGHT_MACHINE] = NEVER_UNDONE,
    [ASKBOOK_PUBLIC_TEXT] = NEVER_UNDONE,
};

static ending ending_of(askbook_kind kind) {
    return (uint32_t)kind < sizeof endings / sizeof endings[0] ? endings[kind] : NO_ENDING;
}

bool askbook_is_kind(askbook_kind kind) {
    return ending_of(kind) != NO_ENDING;
}

static bool same_name(const askbook_question *left, const askbook_question *right) {
    if (left->own == 0 || left->own != right->own) return false;
    if (left->asker != right->asker || left->project != right->project) return false;
    if (!askbook_same_key(&left->item, &right->item)) return false;
    return left->about_kind == right->about_kind && left->about == right->about && left->about_part == right->about_part;
}

const askbook_ask *askbook_named(const askbook *book, const askbook_question *question) {
    for (uint32_t index = 0; index < book->count; index++) {
        const askbook_ask *ask = &book->asks[index];
        if (askbook_is_open(ask) && same_name(&ask->question, question)) return ask;
    }
    return NULL;
}

bool askbook_waits(const askbook_question *question) {
    return question->undo != ASKBOOK_CAN_BE_UNDONE || ending_of(question->kind) != GOES_ON;
}

static bool names_place(const askbook_question *question) {
    bool place = question->place == ASKBOOK_LIVE || question->place == ASKBOOK_ON_A_COPY;
    return place && question->reach != ASKBOOK_NO_REACH && question->reach <= ASKBOOK_ALL_USERS;
}

static bool names_reason(const askbook_question *question) {
    return question->project != 0 && question->why != ASKBOOK_NO_REASON && question->why <= ASKBOOK_TOO_LITTLE_USE;
}

static bool details_fit(const askbook_question *question) {
    if (question->kind == ASKBOOK_APPROVE) return askbook_is_paper(&question->paper);
    if (question->kind == ASKBOOK_LIVE_ONLY_FOR_YOU) return askbook_is_paper(&question->paper) && names_place(question);
    if (question->kind == ASKBOOK_VERSION_FOR_ALL) return askbook_is_paper(&question->paper) && names_reason(question);
    return askbook_waits(question) || question->minutes != 0;
}

static bool needs_choices(const askbook_question *question) {
    bool guard = question->asker == ASKBOOK_FAULTS && question->undo != ASKBOOK_CAN_BE_UNDONE;
    return question->kind == ASKBOOK_CHOOSE && !guard;
}

static bool choices_fit(const askbook_question *question) {
    if (question->choices > ASKBOOK_CHOICES || question->recommended > question->choices) return false;
    if (needs_choices(question) && question->choices == 0) return false;
    return askbook_waits(question) || question->choices == 0 || question->recommended != 0;
}

static askbook_rc check(const askbook_question *question) {
    ending end = ending_of(question->kind);
    if (end == NO_ENDING) return ASKBOOK_UNKNOWN_KIND;
    if (end == NEVER_UNDONE && question->undo == ASKBOOK_CAN_BE_UNDONE) return ASKBOOK_CANNOT_BE_UNDONE;
    if (!askbook_is_key(&question->ask) || question->person == 0 || question->asker == 0) return ASKBOOK_INCOMPLETE;
    if (!details_fit(question)) return ASKBOOK_INCOMPLETE;
    return choices_fit(question) ? ASKBOOK_APPLIED : ASKBOOK_NO_SUCH_CHOICE;
}

static bool is_choice_of_agent(const askbook_question *question) {
    return question->kind == ASKBOOK_CHOOSE && question->from == ASKBOOK_FROM_AGENT;
}

static bool is_one_too_many(const askbook *book, const askbook_question *question) {
    uint32_t choices = 0;
    if (askbook_waits(question) || !is_choice_of_agent(question)) return false;
    for (uint32_t index = 0; index < book->count; index++) {
        const askbook_ask *ask = &book->asks[index];
        if (askbook_is_open(ask) && is_choice_of_agent(&ask->question) && ask->question.person == question->person) choices++;
    }
    return choices >= ASKBOOK_AGENT_CHOICES;
}

static bool goes_before(const askbook_ask *ask, const askbook_ask *other) {
    if (askbook_is_open(ask) || askbook_is_open(other)) return !askbook_is_open(ask);
    return ask->settled.number < other->settled.number;
}

static askbook_ask *place_for(askbook *book) {
    askbook_ask *place = &book->asks[0];
    if (book->count < ASKBOOK_ROWS) {
        book->count++;
        return &book->asks[book->count - 1u];
    }
    for (uint32_t index = 1; index < ASKBOOK_ROWS; index++) {
        if (goes_before(&book->asks[index], place)) place = &book->asks[index];
    }
    return place;
}

static askbook_rc check_new(const askbook *book, const askbook_question *question) {
    askbook_rc rc = check(question);
    if (rc != ASKBOOK_APPLIED) return rc;
    if (askbook_find(book, &question->ask) != NULL) return ASKBOOK_ASK_KNOWN;
    return askbook_named(book, question) != NULL ? ASKBOOK_SAME_QUESTION : ASKBOOK_APPLIED;
}

askbook_rc askbook_enter(askbook *book, const askbook_fact *fact) {
    const askbook_question *question = &fact->question;
    askbook_rc rc = check_new(book, question);
    askbook_grant *grant;
    bool at_once;
    askbook_ask *ask;
    if (rc != ASKBOOK_APPLIED) return rc;
    grant = askbook_narrowest(book, question, fact->time_s);
    at_once = grant == NULL && is_one_too_many(book, question);
    if (grant == NULL && !at_once && book->open == ASKBOOK_OPEN_MOST) return ASKBOOK_FULL;
    ask = place_for(book);
    *ask = (askbook_ask){.question = *question, .asked_s = fact->time_s, .counts_from_s = fact->time_s};
    book->open++;
    if (grant != NULL) askbook_use(book, ask, grant);
    else if (at_once) askbook_go_on(book, ask, ASKBOOK_BY_LIMIT, fact->time_s);
    return ASKBOOK_APPLIED;
}
