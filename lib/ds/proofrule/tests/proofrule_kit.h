#ifndef LIB_DS_PROOFRULE_TESTS_PROOFRULE_KIT_H
#define LIB_DS_PROOFRULE_TESTS_PROOFRULE_KIT_H

#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/proofrule/proofrule.h"

typedef struct proofrule_kit {
    proofrule_run runs[PROOFRULE_RUNS + 1];
    uint64_t finds[PROOFRULE_FINDS + 1];
    proofrule_question question;
} proofrule_kit;

void proofrule_kit_empty(proofrule_kit *kit, uint32_t asked);
void proofrule_kit_add(proofrule_kit *kit, uint32_t times, proofrule_run run);
void proofrule_kit_good(proofrule_kit *kit, uint64_t first_tree, uint32_t versions);
void proofrule_kit_find(proofrule_kit *kit, uint64_t tree);
void proofrule_kit_change(proofrule_kit *kit, uint32_t index, proofrule_said said, uint64_t key);
void proofrule_kit_start(proofrule_kit *kit);
void proofrule_kit_proof(proofrule_kit *kit);
void proofrule_kit_proven(ctest_t *test, const proofrule_kit *kit, uint32_t quiet_versions, uint32_t repeats);
void proofrule_kit_says(ctest_t *test, const proofrule_kit *kit, proofrule_answer wanted);

#endif
