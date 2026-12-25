#ifndef LIB_DS_ASKBOOK_ASKBOOK_H
#define LIB_DS_ASKBOOK_ASKBOOK_H

#include <stdbool.h>
#include <stdint.h>

enum {
    ASKBOOK_OPEN_MOST = 512,
    ASKBOOK_ROWS = 1024,
    ASKBOOK_CHOICES = 4,
    ASKBOOK_AGENT_CHOICES = 5,
    ASKBOOK_FAULTS = 9,
    ASKBOOK_HASH_BYTES = 32,
    ASKBOOK_MINUTE_S = 60
};

typedef enum {
    ASKBOOK_NO_KIND = 0,
    ASKBOOK_CONFIRM_EXAMPLES,
    ASKBOOK_LOOK_AT_MOCKUPS,
    ASKBOOK_LIVE_ONLY_FOR_YOU,
    ASKBOOK_APPROVE,
    ASKBOOK_CHOOSE,
    ASKBOOK_START_THIS,
    ASKBOOK_PRIORITY,
    ASKBOOK_MONEY,
    ASKBOOK_VERSION_FOR_ALL,
    ASKBOOK_DELETE_FOR_GOOD,
    ASKBOOK_KEY_RIGHT_MACHINE,
    ASKBOOK_PUBLIC_TEXT
} askbook_kind;

typedef enum { ASKBOOK_LASTS = 0, ASKBOOK_CAN_BE_UNDONE } askbook_undo;

typedef enum { ASKBOOK_FROM_OTHERS = 0, ASKBOOK_FROM_AGENT } askbook_from;

typedef enum { ASKBOOK_NO_PLACE = 0, ASKBOOK_LIVE, ASKBOOK_ON_A_COPY } askbook_place;

typedef enum { ASKBOOK_NO_REACH = 0, ASKBOOK_ONE_PERSON, ASKBOOK_A_SHARE, ASKBOOK_ALL_USERS } askbook_reach;

typedef enum { ASKBOOK_NO_REASON = 0, ASKBOOK_PLAN_ASKS, ASKBOOK_WORSE_FIGURE, ASKBOOK_TOO_LITTLE_USE } askbook_why;

typedef enum {
    ASKBOOK_NO_ANSWER = 0,
    ASKBOOK_YES,
    ASKBOOK_SEND_BACK,
    ASKBOOK_QUESTION_BACK,
    ASKBOOK_CHOICE,
    ASKBOOK_LATER
} askbook_answer;

typedef enum {
    ASKBOOK_STANDS_OPEN = 0,
    ASKBOOK_BY_PERSON,
    ASKBOOK_BY_SILENCE,
    ASKBOOK_BY_LIMIT,
    ASKBOOK_BY_AGENT,
    ASKBOOK_BY_WITHDRAWAL
} askbook_how;

typedef struct askbook_key {
    uint64_t seq;
    uint32_t cluster;
    uint32_t epoch;
} askbook_key;

typedef struct askbook_paper {
    uint8_t hash[ASKBOOK_HASH_BYTES];
    uint32_t length;
} askbook_paper;

typedef struct askbook_question {
    askbook_key ask;
    askbook_key item;
    uint64_t asker;
    askbook_paper paper;
    askbook_kind kind;
    uint32_t person;
    uint32_t project;
    askbook_why why;
    askbook_place place;
    askbook_reach reach;
    uint32_t choices;
    uint32_t recommended;
    uint32_t minutes;
    askbook_undo undo;
    askbook_from from;
} askbook_question;

typedef struct askbook_settlement {
    uint64_t number;
    uint64_t time_s;
    askbook_paper decision;
    askbook_how how;
    askbook_how overruled;
    askbook_answer answer;
    uint32_t choice;
    uint32_t person;
} askbook_settlement;

typedef struct askbook_ask {
    askbook_question question;
    uint64_t asked_s;
    uint64_t counts_from_s;
    askbook_settlement settled;
} askbook_ask;

typedef struct askbook {
    uint64_t settlements;
    uint32_t count;
    uint32_t open;
    askbook_ask asks[ASKBOOK_ROWS];
} askbook;

typedef enum {
    ASKBOOK_NO_FACT = 0,
    ASKBOOK_ASKED,
    ASKBOOK_ANSWERED,
    ASKBOOK_OVERRULED,
    ASKBOOK_TAKEN_BACK,
    ASKBOOK_SILENT,
    ASKBOOK_DECIDED,
    ASKBOOK_NEWER_PAPER,
    ASKBOOK_WITHDRAWN,
    ASKBOOK_ITEM_CLOSED,
    ASKBOOK_VERSION_STOPPED
} askbook_fact_kind;

typedef struct askbook_fact {
    askbook_question question;
    askbook_key ask;
    askbook_key item;
    uint64_t asker;
    uint64_t time_s;
    askbook_paper paper;
    uint8_t seen[ASKBOOK_HASH_BYTES];
    askbook_fact_kind kind;
    uint32_t person;
    askbook_answer answer;
    uint32_t choice;
    bool owner;
    bool team;
    bool step_open;
} askbook_fact;

typedef enum {
    ASKBOOK_APPLIED = 0,
    ASKBOOK_UNKNOWN_FACT,
    ASKBOOK_UNKNOWN_KIND,
    ASKBOOK_INCOMPLETE,
    ASKBOOK_NO_SUCH_CHOICE,
    ASKBOOK_CANNOT_BE_UNDONE,
    ASKBOOK_ASK_KNOWN,
    ASKBOOK_FULL,
    ASKBOOK_NO_SUCH_ASK,
    ASKBOOK_STILL_OPEN,
    ASKBOOK_ALREADY_SETTLED,
    ASKBOOK_MAY_NOT,
    ASKBOOK_OTHER_PAPER,
    ASKBOOK_WAITS_FOR_A_PERSON,
    ASKBOOK_NOT_DUE,
    ASKBOOK_NO_DECISION_PAPER,
    ASKBOOK_NOT_ANSWERED,
    ASKBOOK_STEP_ENDED,
    ASKBOOK_NOTHING_OPEN
} askbook_rc;

askbook_rc askbook_apply(askbook *book, const askbook_fact *fact);
const askbook_ask *askbook_find(const askbook *book, const askbook_key *ask);
const askbook_ask *askbook_due(const askbook *book, uint64_t time_s);
bool askbook_waits(const askbook_question *question);

#endif
