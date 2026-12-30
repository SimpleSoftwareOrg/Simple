#ifndef LIB_VIEW_ACTTABLE_ACTTABLE_H
#define LIB_VIEW_ACTTABLE_ACTTABLE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/acts/catalog/acts_catalog.h"
#include "lib/view/declare/declare.h"

typedef enum { ACTTABLE_NO_LEVEL = 0, ACTTABLE_NORMAL, ACTTABLE_TOUCH, ACTTABLE_BY_REACH } acttable_level;

typedef enum {
    ACTTABLE_SIGNED_IN = 1,
    ACTTABLE_WHOSE = 2,
    ACTTABLE_OWNER = 4,
    ACTTABLE_TEAM = 8,
    ACTTABLE_AGENT = 16,
    ACTTABLE_MACHINE = 32
} acttable_who;

enum {
    ACTTABLE_PROGRAMS = ACTTABLE_AGENT | ACTTABLE_MACHINE,
    ACTTABLE_PEOPLE = ACTTABLE_SIGNED_IN | ACTTABLE_WHOSE | ACTTABLE_OWNER | ACTTABLE_TEAM,
    ACTTABLE_RULES = 13
};

typedef enum {
    ACTTABLE_NO_QUESTION = 0,
    ACTTABLE_MONEY,
    ACTTABLE_VERSION_FOR_ALL,
    ACTTABLE_LIVE_ONLY_FOR_YOU,
    ACTTABLE_DELETE_FOR_GOOD,
    ACTTABLE_KEY_RIGHT_MACHINE,
    ACTTABLE_PUBLIC_TEXT,
    ACTTABLE_FAULT_WITHOUT_GUARD
} acttable_question;

typedef enum { ACTTABLE_NO_REACH = 0, ACTTABLE_ONE_PERSON, ACTTABLE_A_SHARE, ACTTABLE_ALL_USERS } acttable_reach;

typedef enum { ACTTABLE_NOT_KNOWN_WHY = 0, ACTTABLE_PLAN_ASKS, ACTTABLE_WORSE_FIGURE, ACTTABLE_TOO_LITTLE_USE } acttable_why;

typedef struct acttable_row {
    const char *name;
    uint32_t who;
    acttable_level level;
    acttable_question question;
    uint32_t act;
    uint16_t event;
    bool kept;
} acttable_row;

typedef struct acttable {
    const acttable_row *rows;
    uint32_t count;
} acttable;

typedef struct acttable_asker {
    uint32_t person;
    uint32_t kind;
    bool token;
    bool owner;
} acttable_asker;

typedef struct acttable_facts {
    uint32_t whose;
    acttable_reach reach;
    bool team;
} acttable_facts;

typedef enum { ACTTABLE_NO = 0, ACTTABLE_TOUCH_FIRST, ACTTABLE_YES } acttable_verdict;

typedef enum {
    ACTTABLE_NO_REASON = 0,
    ACTTABLE_NO_ROW,
    ACTTABLE_UNSOUND_ROW,
    ACTTABLE_UNKNOWN_ASKER,
    ACTTABLE_UNKNOWN_REACH,
    ACTTABLE_NOT_FOR_PROGRAMS,
    ACTTABLE_NOT_FOR_PEOPLE,
    ACTTABLE_NOT_OF_THIS_TEAM,
    ACTTABLE_NOT_YOURS,
    ACTTABLE_OWNERS_ONLY
} acttable_reason;

typedef struct acttable_answer {
    acttable_verdict verdict;
    acttable_reason reason;
    uint32_t act;
} acttable_answer;

typedef struct acttable_rule {
    acttable_question question;
    uint32_t act;
    uint32_t who;
} acttable_rule;

typedef enum {
    ACTTABLE_FINE = 0,
    ACTTABLE_E_ROWS,
    ACTTABLE_E_NAME,
    ACTTABLE_E_TWICE,
    ACTTABLE_E_EVENT,
    ACTTABLE_E_WHO,
    ACTTABLE_E_LEVEL,
    ACTTABLE_E_ACT,
    ACTTABLE_E_REACH,
    ACTTABLE_E_PROGRAM,
    ACTTABLE_E_QUESTION,
    ACTTABLE_E_RIGHT
} acttable_problem;

typedef struct acttable_fault {
    acttable_problem problem;
    uint32_t row;
} acttable_fault;

__attribute__((warn_unused_result)) const acttable_row *acttable_find(const acttable *table, const char *name);
__attribute__((warn_unused_result)) acttable_answer acttable_may(const acttable_row *row, const acttable_asker *asker, const acttable_facts *facts);
__attribute__((warn_unused_result)) acttable_answer acttable_question_may(acttable_question question, uint32_t act, const acttable_asker *asker,
                                                                          const acttable_facts *facts);
__attribute__((warn_unused_result)) const acttable_rule *acttable_rule_of(acttable_question question, uint32_t act);
__attribute__((warn_unused_result)) const acttable_rule *acttable_rule_at(uint32_t index);
__attribute__((warn_unused_result)) acttable_level acttable_level_of(uint32_t act);
__attribute__((warn_unused_result)) bool acttable_standing_may(acttable_question question, acttable_why why);
__attribute__((warn_unused_result)) bool acttable_ok(const acttable *table, acttable_fault *fault);
__attribute__((warn_unused_result)) const char *acttable_covers(const acttable *table, const declare_table *declared);

#endif
