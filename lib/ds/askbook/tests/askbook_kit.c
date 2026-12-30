#include "lib/ds/askbook/tests/askbook_kit.h"

#include <stddef.h>
#include <string.h>

enum { LENGTH = 90 };

askbook_key kit_key(uint64_t seq) {
    return (askbook_key){.seq = seq, .cluster = 1, .epoch = 2};
}

askbook_paper kit_paper(uint8_t mark) {
    askbook_paper paper = {.length = LENGTH};
    paper.hash[0] = 1;
    paper.hash[ASKBOOK_HASH_BYTES - 1] = mark;
    return paper;
}

static askbook_undo undo_of(askbook_kind kind) {
    return kind < ASKBOOK_MONEY ? ASKBOOK_CAN_BE_UNDONE : ASKBOOK_LASTS;
}

askbook_question askbook_kit_question(uint64_t seq, askbook_kind kind) {
    askbook_question question = {.asker = KIT_ASKER, .kind = kind, .person = KIT_PERSON, .minutes = KIT_MINUTES};
    question.ask = kit_key(seq);
    question.item = kit_key(KIT_ITEM);
    question.paper = kit_paper(KIT_PAPER);
    question.undo = undo_of(kind);
    if (kind == ASKBOOK_LIVE_ONLY_FOR_YOU) {
        question.place = ASKBOOK_LIVE;
        question.reach = ASKBOOK_A_SHARE;
    }
    if (kind == ASKBOOK_VERSION_FOR_ALL) {
        question.project = KIT_PROJECT;
        question.why = ASKBOOK_WORSE_FIGURE;
    }
    if (kind == ASKBOOK_CHOOSE) {
        question.choices = KIT_CHOICES;
        question.recommended = KIT_RECOMMENDED;
    }
    return question;
}

askbook_question kit_choice(uint64_t seq, uint32_t person) {
    askbook_question question = askbook_kit_question(seq, ASKBOOK_CHOOSE);
    question.person = person;
    question.from = ASKBOOK_FROM_AGENT;
    return question;
}

askbook_rc askbook_kit_ask(askbook *book, const askbook_question *question) {
    return askbook_apply(book, &(askbook_fact){.kind = ASKBOOK_ASKED, .question = *question, .time_s = KIT_START_S});
}

askbook_rc askbook_kit_ask_kind(askbook *book, uint64_t seq, askbook_kind kind) {
    askbook_question question = askbook_kit_question(seq, kind);
    return askbook_kit_ask(book, &question);
}

askbook_fact kit_word(uint64_t seq, askbook_answer answer) {
    askbook_fact fact = {.kind = ASKBOOK_ANSWERED, .answer = answer, .person = KIT_PERSON, .time_s = KIT_START_S};
    askbook_paper paper = kit_paper(KIT_PAPER);
    fact.ask = kit_key(seq);
    memcpy(fact.seen, paper.hash, sizeof fact.seen);
    return fact;
}

askbook_fact kit_decision(uint64_t seq, uint32_t choice) {
    askbook_fact fact = kit_word(seq, ASKBOOK_CHOICE);
    fact.kind = ASKBOOK_DECIDED;
    fact.choice = choice;
    fact.person = 0;
    fact.paper = kit_paper(KIT_DECISION);
    return fact;
}

askbook_fact kit_take_back(uint64_t seq, uint32_t person) {
    askbook_fact fact = {.kind = ASKBOOK_TAKEN_BACK, .person = person, .step_open = true, .time_s = KIT_START_S};
    fact.ask = kit_key(seq);
    return fact;
}

askbook_rc kit_say(askbook *book, uint64_t seq, askbook_answer answer) {
    askbook_fact fact = kit_word(seq, answer);
    return askbook_apply(book, &fact);
}

askbook_rc kit_silent(askbook *book, uint64_t seq, uint64_t time_s) {
    askbook_fact fact = {.kind = ASKBOOK_SILENT, .time_s = time_s};
    fact.ask = kit_key(seq);
    return askbook_apply(book, &fact);
}

askbook_rc kit_newer(askbook *book, uint64_t seq, uint8_t mark) {
    askbook_fact fact = {.kind = ASKBOOK_NEWER_PAPER, .time_s = KIT_START_S};
    fact.ask = kit_key(seq);
    fact.paper = kit_paper(mark);
    return askbook_apply(book, &fact);
}

askbook_rc kit_close_item(askbook *book, uint64_t item) {
    askbook_fact fact = {.kind = ASKBOOK_ITEM_CLOSED, .time_s = KIT_START_S};
    fact.item = kit_key(item);
    return askbook_apply(book, &fact);
}

askbook_rc kit_stop_version(askbook *book, uint8_t mark) {
    askbook_fact fact = {.kind = ASKBOOK_VERSION_STOPPED, .time_s = KIT_START_S};
    fact.paper = kit_paper(mark);
    return askbook_apply(book, &fact);
}

void kit_tick(askbook *book, uint64_t time_s) {
    const askbook_ask *ask = askbook_due(book, time_s);
    askbook_rc rc = ASKBOOK_APPLIED;
    for (; ask != NULL && rc == ASKBOOK_APPLIED; ask = askbook_due(book, time_s)) {
        rc = kit_silent(book, ask->question.ask.seq, time_s);
    }
}

void kit_year(askbook *book) {
    for (uint32_t passed = 0; passed <= KIT_YEAR_S; passed += KIT_TICK_S) kit_tick(book, UINT64_C(0) + KIT_START_S + passed);
}

const askbook_settlement *kit_settled(const askbook *book, uint64_t seq) {
    static const askbook_settlement nothing = {0};
    askbook_key key = kit_key(seq);
    const askbook_ask *ask = askbook_find(book, &key);
    return ask == NULL ? &nothing : &ask->settled;
}
