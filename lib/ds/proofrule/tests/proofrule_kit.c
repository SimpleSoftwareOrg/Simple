#include "lib/ds/proofrule/tests/proofrule_kit.h"

#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/proofrule/proofrule.h"

enum { KIT_KEY = 77, KIT_VERSIONS = 4000, KIT_REPEATS = 20, KIT_FIRST_GOOD = 1001, KIT_GOOD = 300, KIT_PARTS = 31 };

void proofrule_kit_empty(proofrule_kit *kit, uint32_t asked) {
    kit->question = (proofrule_question){
        .runs = kit->runs,
        .finds = kit->finds,
        .expected = KIT_KEY,
        .versions = KIT_VERSIONS,
        .asked = asked,
    };
}

void proofrule_kit_add(proofrule_kit *kit, uint32_t times, proofrule_run run) {
    for (uint32_t time = 0; time < times; time++) {
        kit->runs[kit->question.count] = run;
        kit->question.count++;
    }
}

void proofrule_kit_good(proofrule_kit *kit, uint64_t first_tree, uint32_t versions) {
    for (uint32_t version = 0; version < versions; version++) {
        proofrule_kit_add(kit, 1, (proofrule_run){first_tree + version, 0, PROOFRULE_GOOD, PROOFRULE_GREEN});
    }
}

void proofrule_kit_find(proofrule_kit *kit, uint64_t tree) {
    kit->finds[kit->question.find_count] = tree;
    kit->question.find_count++;
}

void proofrule_kit_change(proofrule_kit *kit, uint32_t index, proofrule_said said, uint64_t key) {
    kit->runs[index].said = said;
    kit->runs[index].key = key;
}

void proofrule_kit_start(proofrule_kit *kit) {
    proofrule_kit_empty(kit, KIT_PARTS);
    proofrule_kit_add(kit, 1, (proofrule_run){1, KIT_KEY, PROOFRULE_BROKEN, PROOFRULE_RED});
    proofrule_kit_add(kit, KIT_REPEATS, (proofrule_run){2, 0, PROOFRULE_REPAIRED, PROOFRULE_GREEN});
    proofrule_kit_add(kit, 1, (proofrule_run){3, KIT_KEY, PROOFRULE_TAKEN_OUT, PROOFRULE_RED});
}

void proofrule_kit_proof(proofrule_kit *kit) {
    proofrule_kit_start(kit);
    proofrule_kit_good(kit, KIT_FIRST_GOOD, KIT_GOOD);
}

void proofrule_kit_proven(ctest_t *test, const proofrule_kit *kit, uint32_t quiet_versions, uint32_t repeats) {
    proofrule_answer wanted = {.reason = PROOFRULE_PROVEN, .quiet_versions = quiet_versions, .repeats = repeats};
    wanted.left_out = KIT_PARTS - kit->question.asked;
    proofrule_kit_says(test, kit, wanted);
}

void proofrule_kit_says(ctest_t *test, const proofrule_kit *kit, proofrule_answer wanted) {
    proofrule_answer answer = proofrule_judge(&kit->question);
    CHECK_EQ_U64(test, answer.reason, wanted.reason);
    CHECK_EQ_U64(test, answer.part, wanted.part);
    CHECK_EQ_U64(test, answer.tree, wanted.tree);
    CHECK_EQ_U64(test, answer.seen, wanted.seen);
    CHECK_EQ_U64(test, answer.needed, wanted.needed);
    CHECK_EQ_U64(test, answer.left_out, wanted.left_out);
    CHECK_EQ_U64(test, answer.quiet_versions, wanted.quiet_versions);
    CHECK_EQ_U64(test, answer.repeats, wanted.repeats);
}
