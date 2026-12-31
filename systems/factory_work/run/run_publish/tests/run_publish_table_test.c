#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_publish/run_publish.h"
#include "systems/factory_work/run/run_publish/src/run_publish_glue.h"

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

static void store(uint8_t step, uint8_t fill) {
    ev_head head = {.seq = SEQ + 1u};
    io_blob_stored text = {.stream = steps_id(SEQ, (STEPS_PUBLISH_FIRST + step) & UINT8_MAX), .bytes = 1u,
                           .source = IO_SOURCE_PARTS, .outcome = IO_STORED_OK};
    memset(text.hash, fill, sizeof text.hash);
    run_publish_table_on_blob(&table, &head, &text);
}

static void t_both_texts_lead_to_the_scan(ctest_t *test) {
    fill();
    table.slots[0].step = PUBLISH_STEP_MESSAGE;
    store(PUBLISH_STEP_MESSAGE, 1u);
    CHECK_EQ_U64(test, table.slots[0].step, PUBLISH_STEP_MESSAGE);
    store(PUBLISH_STEP_REQUEST, 2u);
    CHECK_EQ_U64(test, table.slots[0].step, PUBLISH_STEP_SCAN);
    CHECK_EQ_U64(test, table.slots[0].message[0], 1u);
    CHECK_EQ_U64(test, table.slots[0].request[0], 2u);
}

static void t_a_scan_recorded_with_two_files_folds_the_same(ctest_t *test) {
    static run_publish_table three;
    ev_head head = {.seq = SEQ + 2u};
    run_wanted want = {.run_id = steps_id(SEQ, STEPS_PUBLISH_FIRST + PUBLISH_STEP_SCAN), .task_id = RUN,
                       .arg_count = 3u, .program_bytes = 20u, .cwd_bytes = 6u, .args_bytes = 195u};
    fill();
    run_publish_table_on_asked(&table, &head, &want);
    CHECK_EQ_U64(test, table.slots[0].step, PUBLISH_STEP_SCAN);
    three = table;
    fill();
    want.arg_count = 2u;
    want.program_bytes = 12u;
    want.args_bytes = 130u;
    run_publish_table_on_asked(&table, &head, &want);
    CHECK_EQ_MEM(test, &table, sizeof table, &three, sizeof three);
}

static void t_a_step_past_the_table_ends(ctest_t *test) {
    run_publish_slot slot = {0};
    for (uint8_t step = RUN_PUBLISH_ENDED;; step++) {
        slot.step = step;
        CHECK_EQ_U64(test, run_publish_next(&slot), RUN_PUBLISH_ENDED);
        if (step == UINT8_MAX) break;
    }
}

CTEST_SUITE("run_publish_table",
            {"a_step_finds_its_slot", t_a_step_finds_its_slot},
            {"the_comparison_stands_before_the_push", t_the_comparison_stands_before_the_push},
            {"both_texts_lead_to_the_scan", t_both_texts_lead_to_the_scan},
            {"a_scan_recorded_with_two_files_folds_the_same", t_a_scan_recorded_with_two_files_folds_the_same},
            {"a_step_past_the_table_ends", t_a_step_past_the_table_ends},
            {"the_oldest_ended_slot_is_reused", t_the_oldest_ended_slot_is_reused})
