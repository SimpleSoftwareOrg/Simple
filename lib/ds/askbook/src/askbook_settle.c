#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/askbook/askbook.h"
#include "lib/ds/askbook/src/askbook_internal.h"

bool askbook_is_open(const askbook_ask *ask) {
    return ask->settled.how == ASKBOOK_STANDS_OPEN;
}

bool askbook_is_due(const askbook_ask *ask, uint64_t time_s) {
    return time_s >= ask->counts_from_s && (time_s - ask->counts_from_s) / ASKBOOK_MINUTE_S >= ask->question.minutes;
}

void askbook_settle(askbook *book, askbook_ask *ask, const askbook_settlement *settlement) {
    if (askbook_is_open(ask)) book->open--;
    book->settlements++;
    ask->settled = *settlement;
    ask->settled.number = book->settlements;
}

void askbook_go_on(askbook *book, askbook_ask *ask, askbook_how how, uint64_t time_s) {
    askbook_settlement settlement = {.time_s = time_s, .how = how, .choice = ask->question.recommended};
    settlement.answer = settlement.choice == 0 ? ASKBOOK_NO_ANSWER : ASKBOOK_CHOICE;
    askbook_settle(book, ask, &settlement);
}

static askbook_rc must_be_open(const askbook_ask *ask) {
    if (ask == NULL) return ASKBOOK_NO_SUCH_ASK;
    return askbook_is_open(ask) ? ASKBOOK_APPLIED : ASKBOOK_ALREADY_SETTLED;
}

static bool is_final(const askbook_ask *ask) {
    return ask->settled.how == ASKBOOK_BY_PERSON || ask->settled.how == ASKBOOK_BY_WITHDRAWAL;
}

static bool is_of_the_team(const askbook_question *question, const askbook_fact *fact) {
    return question->kind == ASKBOOK_LIVE_ONLY_FOR_YOU && question->project != 0 && fact->team;
}

static bool may_answer(const askbook_question *question, const askbook_fact *fact) {
    if (fact->person == 0) return false;
    if (question->kind == ASKBOOK_VERSION_FOR_ALL) return fact->team;
    return fact->owner || fact->person == question->person || is_of_the_team(question, fact);
}

static bool saw_the_paper(const askbook_question *question, const askbook_fact *fact) {
    return memcmp(question->paper.hash, fact->seen, sizeof fact->seen) == 0;
}

static bool leaves_open(askbook_answer answer) {
    return answer == ASKBOOK_QUESTION_BACK || answer == ASKBOOK_LATER;
}

static bool answer_fits(const askbook_question *question, const askbook_fact *fact) {
    if (fact->answer == ASKBOOK_CHOICE) return fact->choice != 0 && fact->choice <= question->choices;
    return fact->answer == ASKBOOK_SEND_BACK || (fact->answer == ASKBOOK_YES && question->choices == 0);
}

static askbook_rc check_answer(const askbook_question *question, const askbook_fact *fact) {
    if (fact->answer == ASKBOOK_OWN_WORDS) {
        return question->kind == ASKBOOK_CHOOSE && question->choices != 0 ? ASKBOOK_APPLIED : ASKBOOK_NO_OWN_WORDS;
    }
    return answer_fits(question, fact) ? ASKBOOK_APPLIED : ASKBOOK_NO_SUCH_CHOICE;
}

static askbook_settlement settlement_of(const askbook_fact *fact, askbook_how how) {
    askbook_settlement settlement = {.time_s = fact->time_s, .how = how, .answer = fact->answer, .person = fact->person};
    if (fact->answer == ASKBOOK_CHOICE) settlement.choice = fact->choice;
    return settlement;
}

static void start_anew(askbook_ask *ask, uint64_t time_s) {
    if (time_s > ask->counts_from_s) ask->counts_from_s = time_s;
}

askbook_rc askbook_hear(askbook *book, const askbook_fact *fact) {
    askbook_ask *ask = askbook_row(book, &fact->ask);
    askbook_settlement settlement = settlement_of(fact, ASKBOOK_BY_PERSON);
    askbook_rc rc = must_be_open(ask);
    if (rc != ASKBOOK_APPLIED) return rc;
    if (!may_answer(&ask->question, fact)) return ASKBOOK_MAY_NOT;
    if (!saw_the_paper(&ask->question, fact)) return ASKBOOK_OTHER_PAPER;
    if (leaves_open(fact->answer)) {
        if (fact->answer == ASKBOOK_QUESTION_BACK) ask->questions_back++;
        start_anew(ask, fact->time_s);
        return ASKBOOK_APPLIED;
    }
    rc = check_answer(&ask->question, fact);
    if (rc != ASKBOOK_APPLIED) return rc;
    askbook_settle(book, ask, &settlement);
    return ASKBOOK_APPLIED;
}

askbook_rc askbook_hear_reply(askbook *book, const askbook_fact *fact) {
    askbook_ask *ask = askbook_row(book, &fact->ask);
    askbook_rc rc = must_be_open(ask);
    if (rc != ASKBOOK_APPLIED) return rc;
    if (ask->questions_back == 0) return ASKBOOK_NO_QUESTION_BACK;
    ask->questions_back--;
    start_anew(ask, fact->time_s);
    return ASKBOOK_APPLIED;
}

static askbook_rc may_overrule(const askbook_ask *ask, const askbook_fact *fact) {
    if (ask == NULL) return ASKBOOK_NO_SUCH_ASK;
    if (askbook_is_open(ask)) return ASKBOOK_STILL_OPEN;
    if (is_final(ask)) return ASKBOOK_ALREADY_SETTLED;
    if (!may_answer(&ask->question, fact)) return ASKBOOK_MAY_NOT;
    if (!askbook_has_way_back(ask)) return ASKBOOK_CANNOT_BE_UNDONE;
    return saw_the_paper(&ask->question, fact) ? check_answer(&ask->question, fact) : ASKBOOK_OTHER_PAPER;
}

askbook_rc askbook_overrule(askbook *book, const askbook_fact *fact) {
    askbook_ask *ask = askbook_row(book, &fact->ask);
    askbook_settlement settlement = settlement_of(fact, ASKBOOK_BY_PERSON);
    askbook_rc rc = may_overrule(ask, fact);
    if (rc != ASKBOOK_APPLIED) return rc;
    settlement.grant = ask->settled.grant;
    settlement.overruled = ask->settled.how;
    settlement.decision = ask->settled.decision;
    askbook_settle(book, ask, &settlement);
    return ASKBOOK_APPLIED;
}

static askbook_rc may_take_back(const askbook_ask *ask, const askbook_fact *fact) {
    if (askbook_is_open(ask)) return ASKBOOK_STILL_OPEN;
    if (ask->settled.how != ASKBOOK_BY_PERSON) return ASKBOOK_NOT_ANSWERED;
    if (fact->person == 0 || (fact->person != ask->settled.person && !fact->owner)) return ASKBOOK_MAY_NOT;
    if (ask->question.undo != ASKBOOK_CAN_BE_UNDONE) return ASKBOOK_CANNOT_BE_UNDONE;
    return fact->step_open ? ASKBOOK_APPLIED : ASKBOOK_STEP_ENDED;
}

askbook_rc askbook_take_back(askbook *book, const askbook_fact *fact) {
    askbook_ask *ask = askbook_row(book, &fact->ask);
    askbook_rc rc = ask == NULL ? ASKBOOK_NO_SUCH_ASK : may_take_back(ask, fact);
    if (rc != ASKBOOK_APPLIED) return rc;
    if (book->open == ASKBOOK_OPEN_MOST) return ASKBOOK_FULL;
    if (askbook_named(book, &ask->question) != NULL) return ASKBOOK_SAME_QUESTION;
    ask->settled = (askbook_settlement){0};
    ask->questions_back = 0;
    start_anew(ask, fact->time_s);
    book->open++;
    return ASKBOOK_APPLIED;
}

askbook_rc askbook_end_by_silence(askbook *book, const askbook_fact *fact) {
    askbook_ask *ask = askbook_row(book, &fact->ask);
    askbook_rc rc = must_be_open(ask);
    if (rc != ASKBOOK_APPLIED) return rc;
    if (askbook_waits(&ask->question)) return ASKBOOK_WAITS_FOR_A_PERSON;
    if (!askbook_is_due(ask, fact->time_s)) return ASKBOOK_NOT_DUE;
    askbook_go_on(book, ask, ASKBOOK_BY_SILENCE, fact->time_s);
    return ASKBOOK_APPLIED;
}

askbook_rc askbook_decide(askbook *book, const askbook_fact *fact) {
    askbook_ask *ask = askbook_row(book, &fact->ask);
    askbook_settlement settlement = settlement_of(fact, ASKBOOK_BY_AGENT);
    askbook_rc rc = must_be_open(ask);
    if (rc != ASKBOOK_APPLIED) return rc;
    if (askbook_waits(&ask->question)) return ASKBOOK_WAITS_FOR_A_PERSON;
    if (!askbook_is_paper(&fact->paper)) return ASKBOOK_NO_DECISION_PAPER;
    if (!saw_the_paper(&ask->question, fact)) return ASKBOOK_OTHER_PAPER;
    if (fact->answer == ASKBOOK_OWN_WORDS) return ASKBOOK_NO_OWN_WORDS;
    if (!answer_fits(&ask->question, fact)) return ASKBOOK_NO_SUCH_CHOICE;
    settlement.person = 0;
    settlement.decision = fact->paper;
    askbook_settle(book, ask, &settlement);
    return ASKBOOK_APPLIED;
}

askbook_rc askbook_renew_paper(askbook *book, const askbook_fact *fact) {
    askbook_ask *ask = askbook_row(book, &fact->ask);
    if (ask == NULL) return ASKBOOK_NO_SUCH_ASK;
    if (!askbook_is_open(ask) && !askbook_has_way_back(ask)) return ASKBOOK_ALREADY_SETTLED;
    if (!askbook_is_paper(&fact->paper)) return ASKBOOK_INCOMPLETE;
    ask->question.paper = fact->paper;
    return ASKBOOK_APPLIED;
}
