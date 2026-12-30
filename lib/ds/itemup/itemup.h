#ifndef LIB_DS_ITEMUP_ITEMUP_H
#define LIB_DS_ITEMUP_ITEMUP_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/designfit/designfit.h"
#include "lib/ds/itembook/itembook.h"

enum {
    ITEMUP_TIMES_MOST = 3,
    ITEMUP_ITEMS_MOST = ITEMBOOK_BELOW_MOST + 1,
    ITEMUP_AGREED_MOST = 64,
    ITEMUP_RESTS_MOST = 1024,
    ITEMUP_HASH_BYTES = 32
};

typedef enum itemup_problem {
    ITEMUP_NOT_POSSIBLE = 1,
    ITEMUP_TOO_SLOW,
    ITEMUP_TOO_COMPLEX,
    ITEMUP_FOREIGN_INTERFACE,
    ITEMUP_FOLDER_NOT_GIVEN
} itemup_problem;

typedef enum itemup_proof_kind { ITEMUP_NO_PROOF = 0, ITEMUP_MEASUREMENT, ITEMUP_FAILING_EXAMPLE } itemup_proof_kind;

typedef struct itemup_proof {
    itemup_proof_kind kind;
    uint32_t example;
    uint8_t paper[ITEMUP_HASH_BYTES];
} itemup_proof;

typedef struct itemup_trouble {
    itembook_key item;
    itembook_key level;
    itemup_problem problem;
    uint32_t ups;
    itemup_proof proof;
} itemup_trouble;

typedef struct itemup_place {
    itembook_key item;
    uint32_t name;
} itemup_place;

typedef enum itemup_agreed_kind { ITEMUP_EXAMPLE = 1, ITEMUP_RULE, ITEMUP_MOCKUP } itemup_agreed_kind;

typedef struct itemup_agreed {
    itemup_agreed_kind kind;
    uint32_t number;
    uint32_t person;
    uint8_t before[ITEMUP_HASH_BYTES];
    uint8_t after[ITEMUP_HASH_BYTES];
} itemup_agreed;

typedef struct itemup_rest {
    uint32_t agreed;
    uint32_t name;
} itemup_rest;

typedef struct itemup_redesign {
    itemup_trouble trouble;
    const designfit_tree *before;
    const designfit_tree *after;
    const itemup_place *places;
    const itemup_agreed *agreed;
    const itemup_rest *rests;
    uint32_t place_count;
    uint32_t agreed_count;
    uint32_t rest_count;
    bool other_change;
} itemup_redesign;

typedef enum itemup_word {
    ITEMUP_NO_SUCH_ITEM = 0,
    ITEMUP_ITEM_CLOSED,
    ITEMUP_UNKNOWN_PROBLEM,
    ITEMUP_NOT_ABOVE,
    ITEMUP_WRONG_DESIGN,
    ITEMUP_ORDINARY_FAULT,
    ITEMUP_GOES_UP,
    ITEMUP_COMES_DOWN,
    ITEMUP_SETTLED,
    ITEMUP_ASKS
} itemup_word;

typedef enum itemup_act {
    ITEMUP_NOTHING = 0,
    ITEMUP_PAUSES,
    ITEMUP_DESIGNS_AGAIN,
    ITEMUP_GOES_ON,
    ITEMUP_CHECKS_AGAIN,
    ITEMUP_GETS_REPAIR,
    ITEMUP_IS_GONE
} itemup_act;

typedef struct itemup_change {
    itembook_key item;
    itemup_act act;
    bool waits_for_person;
} itemup_change;

typedef struct itemup_answer {
    itemup_word word;
    itemup_trouble trouble;
    uint32_t count;
    uint32_t question_count;
    itemup_change changes[ITEMUP_ITEMS_MOST];
    uint32_t questions[ITEMUP_AGREED_MOST];
    designfit_changes parts;
} itemup_answer;

void itemup_raised(const itembook *book, const itemup_trouble *trouble, itemup_answer *answer);
void itemup_redesigned(const itembook *book, const itemup_redesign *redesign, itemup_answer *answer);

#endif
