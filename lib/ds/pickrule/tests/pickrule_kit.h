#ifndef LIB_DS_PICKRULE_TESTS_PICKRULE_KIT_H
#define LIB_DS_PICKRULE_TESTS_PICKRULE_KIT_H

#include <stdint.h>

#include "lib/ds/pickrule/pickrule.h"

enum {
    KIT_ANA = 7,
    KIT_BEN = 8,
    KIT_CLEO = 9,
    KIT_GOAL = 70,
    KIT_OTHER_GOAL = 71,
    KIT_JOB = 4,
    KIT_RUNG = 1,
    KIT_NORTH = 1,
    KIT_SOUTH = 2,
    KIT_NORTH_PROGRAM = 31,
    KIT_SOUTH_PROGRAM = 32,
    KIT_NORTH_MODEL = 41,
    KIT_SOUTH_MODEL = 42,
    KIT_ANA_NEWER = 12,
    KIT_ANA_OLDEST = 11,
    KIT_BEN_NORTH = 10,
    KIT_ANA_SOUTH = 21,
    KIT_ROWS_MOST = 20
};

static const int64_t KIT_NOW_US = 1800000000000000;
static const int64_t KIT_MINUTE_US = 60000000;

typedef enum { KIT_AT_NEWER = 0, KIT_AT_BEN, KIT_AT_OLDEST, KIT_AT_SOUTH, KIT_ACCOUNTS } pickrule_kit_place;

typedef struct pickrule_kit {
    pickrule_account accounts[KIT_ACCOUNTS];
    pickrule_loan loans[2];
    pickrule_binding bindings[2];
    pickrule_vendor vendors[2];
    pickrule_rung rungs[KIT_ROWS_MOST];
    pickrule_rows rows;
    pickrule_question question;
    pickrule_answer answer;
} pickrule_kit;

void pickrule_kit_fill(pickrule_kit *kit);
void pickrule_kit_choose(pickrule_kit *kit);
void pickrule_kit_lend(pickrule_kit *kit, uint64_t person, uint64_t goal, int64_t until_us);
void pickrule_kit_bind(pickrule_kit *kit, uint64_t goal, uint64_t account);
void pickrule_kit_empty(pickrule_kit *kit, pickrule_kit_place place, int64_t minutes);

#endif
