#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_publish/run_publish.h"

enum { RUN = 1000, OTHER = 2000, SEQ = 7000, OTHER_SEQ = 8000 };

static run_publish_table table;

static void fill(void) {
    memset(&table, 0, sizeof table);
    table.slots[0] = (run_publish_slot){.run_id = RUN, .seq = SEQ, .state = RUN_PUBLISH_SLOT_WORKING, .step = PUBLISH_STEP_PUSH, .age = 1u};
    table.slots[1] = (run_publish_slot){.run_id = OTHER, .seq = OTHER_SEQ, .state = RUN_PUBLISH_SLOT_DONE, .age = 2u};
}

static void t_a_step_finds_its_slot(ctest_t *test) {
    fill();
    CHECK_EQ_U64(test, run_publish_step_index(&table, steps_id(SEQ, STEPS_PUBLISH_FIRST + PUBLISH_STEP_PUSH)), 0u);
    CHECK_EQ_U64(test, run_publish_step_index(&table, steps_id(SEQ, STEPS_PUBLISH_FIRST)), RUN_PUBLISH_SLOTS);
    CHECK_EQ_U64(test, run_publish_step_index(&table, steps_id(OTHER_SEQ, STEPS_PUBLISH_FIRST)), RUN_PUBLISH_SLOTS);
    CHECK_EQ_U64(test, run_publish_step_index(&table, RUN), RUN_PUBLISH_SLOTS);
    CHECK_EQ_U64(test, run_publish_store_index(&table, steps_id(SEQ, STEPS_PUBLISH_FIRST + PUBLISH_STEP_REQUEST)), RUN_PUBLISH_SLOTS);
    table.slots[0].step = PUBLISH_STEP_MESSAGE;
    CHECK_EQ_U64(test, run_publish_store_index(&table, steps_id(SEQ, STEPS_PUBLISH_FIRST + PUBLISH_STEP_REQUEST)), 0u);
    CHECK_EQ_U64(test, run_publish_store_index(&table, steps_id(SEQ, STEPS_PUBLISH_FIRST)), RUN_PUBLISH_SLOTS);
    CHECK_EQ_U64(test, run_publish_step_index(&table, steps_id(SEQ, STEPS_PUBLISH_FIRST + PUBLISH_STEP_REQUEST)), RUN_PUBLISH_SLOTS);
}

static void t_the_comparison_stands_before_the_push(ctest_t *test) {
    uint64_t compare = steps_id(SEQ, STEPS_PUBLISH_FIRST + PUBLISH_STEP_DIFF);
    fill();
    table.slots[0].step = PUBLISH_STEP_HEAD;
    CHECK_EQ_U64(test, run_publish_next(&table.slots[0]), PUBLISH_STEP_DIFF);
    table.slots[0].step = PUBLISH_STEP_DIFF;
    CHECK_EQ_U64(test, run_publish_next(&table.slots[0]), PUBLISH_STEP_PUSH);
    CHECK_EQ_U64(test, run_publish_step_index(&table, compare), 0u);
    CHECK_EQ_U64(test, run_publish_store_index(&table, compare), RUN_PUBLISH_SLOTS);
    table.slots[0].step = PUBLISH_STEP_MESSAGE;
    CHECK_EQ_U64(test, run_publish_store_index(&table, compare), RUN_PUBLISH_SLOTS);
    CHECK_EQ_U64(test, run_publish_asked_index(&table, compare), RUN_PUBLISH_SLOTS);
}

static void t_the_oldest_ended_slot_is_reused(ctest_t *test) {
    fill();
    CHECK_EQ_U64(test, run_publish_free_slot(&table), 1u);
    table.slots[0].state = RUN_PUBLISH_SLOT_FAILED;
    CHECK_EQ_U64(test, run_publish_free_slot(&table), 0u);
    table.slots[0].state = RUN_PUBLISH_SLOT_WORKING;
    table.slots[1].state = RUN_PUBLISH_SLOT_WORKING;
    CHECK_EQ_U64(test, run_publish_free_slot(&table), RUN_PUBLISH_SLOTS);
    CHECK_EQ_U64(test, run_publish_free_slot(NULL), RUN_PUBLISH_SLOTS);
}

CTEST_SUITE("run_publish_table",
            {"a_step_finds_its_slot", t_a_step_finds_its_slot},
            {"the_comparison_stands_before_the_push", t_the_comparison_stands_before_the_push},
            {"the_oldest_ended_slot_is_reused", t_the_oldest_ended_slot_is_reused})
