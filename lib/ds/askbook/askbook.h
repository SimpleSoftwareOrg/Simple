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
    ASKBOOK_MINUTE_S = 60,
    ASKBOOK_GRANTS_MOST = 64,
    ASKBOOK_GRANT_DAYS = 90,
    ASKBOOK_WORDS_BYTES = 540,
    ASKBOOK_DAY_S = 86400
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
    ASKBOOK_LATER,
    ASKBOOK_OWN_WORDS
} askbook_answer;

typedef enum {
    ASKBOOK_STANDS_OPEN = 0,
    ASKBOOK_BY_PERSON,
    ASKBOOK_BY_SILENCE,
    ASKBOOK_BY_LIMIT,
    ASKBOOK_BY_AGENT,
    ASKBOOK_BY_WITHDRAWAL,
    ASKBOOK_BY_STANDING_YES
} askbook_how;

typedef enum { ASKBOOK_NOT_SAID = 0, ASKBOOK_MAY_STAND, ASKBOOK_MAY_NOT_STAND } askbook_standing;

typedef enum { ASKBOOK_NO_SCOPE = 0, ASKBOOK_ONE_PROJECT, ASKBOOK_ALL_PROJECTS } askbook_over;

typedef enum {
    ASKBOOK_GRANT_HOLDS = 0,
    ASKBOOK_TIME_IS_OVER,
    ASKBOOK_USED_UP,
    ASKBOOK_BACK_BY_GIVER,
    ASKBOOK_BACK_BY_OWNER
} askbook_grant_end;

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
    uint64_t about;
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
    askbook_standing standing;
    uint32_t about_kind;
    uint32_t about_part;
    uint32_t own;
} askbook_question;

typedef struct askbook_settlement {
    uint64_t number;
    uint64_t time_s;
    uint64_t grant;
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
    uint64_t questions_back;
    askbook_settlement settled;
} askbook_ask;

typedef struct askbook_grant {
    uint64_t number;
    uint64_t act;
    uint64_t until_s;
    uint32_t person;
    uint32_t project;
    askbook_kind kind;
    askbook_over over;
    uint32_t times;
    uint32_t used;
    askbook_grant_end ended;
    uint32_t words_length;
    uint32_t reserved;
    char words[ASKBOOK_WORDS_BYTES];
} askbook_grant;

typedef struct askbook {
    uint64_t settlements;
    uint32_t count;
    uint32_t open;
    askbook_ask asks[ASKBOOK_ROWS];
    askbook_grant grants[ASKBOOK_GRANTS_MOST];
} askbook;

typedef struct askbook_giving {
    askbook_grant grant;
    uint64_t time_s;
    bool owner;
} askbook_giving;

typedef struct askbook_grant_back {
    uint64_t number;
    uint64_t time_s;
    uint32_t person;
    bool owner;
} askbook_grant_back;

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
    ASKBOOK_VERSION_STOPPED,
    ASKBOOK_REPLIED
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
    ASKBOOK_NOTHING_OPEN,
    ASKBOOK_NO_OWN_WORDS,
    ASKBOOK_SAME_QUESTION,
    ASKBOOK_NO_QUESTION_BACK,
    ASKBOOK_NO_ACT,
    ASKBOOK_NEVER_COVERED,
    ASKBOOK_WRONG_END,
    ASKBOOK_GRANT_KNOWN,
    ASKBOOK_GRANTS_FULL,
    ASKBOOK_NO_SUCH_GRANT,
    ASKBOOK_GRANT_OVER
} askbook_rc;

_Static_assert(sizeof(askbook_question) == 144, "a question is 144 bytes without a gap");
_Static_assert(sizeof(askbook_settlement) == 80, "a settlement is 80 bytes without a gap");
_Static_assert(sizeof(askbook_ask) == 248, "an ask is 248 bytes without a gap");
_Static_assert(sizeof(askbook_grant) == 600, "a standing yes is 600 bytes without a gap");
_Static_assert(sizeof(askbook) == 292368, "a book is 292,368 bytes without a gap");

__attribute__((warn_unused_result)) askbook_rc askbook_apply(askbook *book, const askbook_fact *fact);
__attribute__((warn_unused_result)) askbook_rc askbook_give(askbook *book, const askbook_giving *fact);
__attribute__((warn_unused_result)) askbook_rc askbook_take_grant_back(askbook *book, const askbook_grant_back *fact);
__attribute__((warn_unused_result)) const askbook_ask *askbook_find(const askbook *book, const askbook_key *ask);
__attribute__((warn_unused_result)) const askbook_grant *askbook_grant_find(const askbook *book, uint64_t number);
__attribute__((warn_unused_result)) askbook_grant_end askbook_grant_ended(const askbook_grant *grant, uint64_t time_s);
__attribute__((warn_unused_result)) const askbook_ask *askbook_named(const askbook *book, const askbook_question *question);
__attribute__((warn_unused_result)) const askbook_ask *askbook_alone(const askbook *book, uint64_t since_s, uint64_t after);
__attribute__((warn_unused_result)) const askbook_ask *askbook_due(const askbook *book, uint64_t time_s);
__attribute__((warn_unused_result)) bool askbook_waits(const askbook_question *question);
__attribute__((warn_unused_result)) bool askbook_has_way_back(const askbook_ask *ask);

#endif
