#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_brief/run_brief.h"

enum { RUN = 1000, OTHER = 2000 };

static const run_brief_wanted good_want = {.run_id = RUN, .task_id = 3u, .wall_limit_ms = 60000u, .issue = 42u};
static run_brief_table table;

static void t_a_fresh_slot_holds_the_want(ctest_t *test) {
    run_brief_slot slot = run_brief_fresh(&good_want, 5u);
    CHECK_EQ_U64(test, slot.run_id, RUN);
    CHECK_EQ_U64(test, slot.task_id, 3u);
    CHECK_EQ_U64(test, slot.age, 5u);
    CHECK_EQ_U64(test, slot.wall_limit_ms, 60000u);
    CHECK_EQ_U64(test, slot.issue, 42u);
    CHECK_EQ_U64(test, slot.state, RUN_BRIEF_SLOT_WORKING);
    CHECK_EQ_U64(test, slot.step, BRIEF_STEP_ISSUE);
    CHECK_EQ_U64(test, slot.has, 0u);
    CHECK_EQ_U64(test, sizeof(run_brief_table), RUN_BRIEF_TABLE_BYTES);
}

static void t_a_step_id_finds_its_working_slot(ctest_t *test) {
    memset(&table, 0, sizeof table);
    table.slots[2] = run_brief_fresh(&good_want, 1u);
    CHECK_EQ_U64(test, run_brief_index(&table, RUN), 2u);
    CHECK_EQ_U64(test, run_brief_index(&table, OTHER), RUN_BRIEF_SLOTS);
    CHECK_EQ_U64(test, run_brief_index(NULL, RUN), RUN_BRIEF_SLOTS);
    CHECK_EQ_U64(test, run_brief_step_index(&table, brief_step_id(RUN, BRIEF_STEP_ISSUE)), 2u);
    CHECK_EQ_U64(test, run_brief_step_index(&table, brief_step_id(RUN, BRIEF_STEP_HEAD)), RUN_BRIEF_SLOTS);
    CHECK_EQ_U64(test, run_brief_step_index(&table, RUN), RUN_BRIEF_SLOTS);
    table.slots[2].step = BRIEF_STEP_HEAD;
    CHECK_EQ_U64(test, run_brief_step_index(&table, brief_step_id(RUN, BRIEF_STEP_HEAD)), 2u);
    table.slots[2].state = RUN_BRIEF_SLOT_DONE;
    CHECK_EQ_U64(test, run_brief_step_index(&table, brief_step_id(RUN, BRIEF_STEP_HEAD)), RUN_BRIEF_SLOTS);
    CHECK_EQ_U64(test, run_brief_index(&table, RUN), 2u);
}

static void t_refusals_come_in_order(ctest_t *test) {
    run_brief_wanted want = good_want;
    memset(&table, 0, sizeof table);
    CHECK_EQ_U64(test, run_brief_refusal(&table, &want), 0u);
    want.issue = 0u;
    CHECK_EQ_U64(test, run_brief_refusal(&table, &want), RUN_BRIEF_WHY_BAD);
    want = good_want;
    want.run_id = 0u;
    CHECK_EQ_U64(test, run_brief_refusal(&table, &want), RUN_BRIEF_WHY_BAD);
    want.run_id = 72057594037927936u;
    CHECK_EQ_U64(test, run_brief_refusal(&table, &want), RUN_BRIEF_WHY_BAD);
    table.slots[0] = run_brief_fresh(&good_want, 1u);
    CHECK_EQ_U64(test, run_brief_refusal(&table, &good_want), RUN_BRIEF_WHY_TAKEN);
    for (uint32_t index = 0; index < RUN_BRIEF_SLOTS; index++) {
        table.slots[index] = run_brief_fresh(&good_want, index + 1u);
        table.slots[index].run_id = OTHER + index;
    }
    CHECK_EQ_U64(test, run_brief_refusal(&table, &good_want), RUN_BRIEF_WHY_FULL);
}

static void t_the_oldest_ended_slot_is_reused(ctest_t *test) {
    memset(&table, 0, sizeof table);
    CHECK_EQ_U64(test, run_brief_free_slot(&table), 0u);
    for (uint32_t index = 0; index < RUN_BRIEF_SLOTS; index++) {
        table.slots[index] = run_brief_fresh(&good_want, 10u - index);
        table.slots[index].run_id = OTHER + index;
    }
    CHECK_EQ_U64(test, run_brief_free_slot(&table), RUN_BRIEF_SLOTS);
    table.slots[3].state = RUN_BRIEF_SLOT_DONE;
    table.slots[6].state = RUN_BRIEF_SLOT_FAILED;
    CHECK_EQ_U64(test, run_brief_free_slot(&table), 6u);
    CHECK_EQ_U64(test, run_brief_free_slot(NULL), RUN_BRIEF_SLOTS);
}

static void t_a_step_passes_only_with_its_output(ctest_t *test) {
    run_brief_slot slot = run_brief_fresh(&good_want, 1u);
    proc_exited good = {.run_id = 1u, .stdout_chunks = 1u, .term_kind = PROC_TERM_EXITED};
    proc_exited bad = good;
    bad.exit_code = 1;
    CHECK_EQ_U64(test, run_brief_verdict(&slot, &bad), RUN_BRIEF_WHY_EXIT);
    bad = good;
    bad.term_kind = PROC_TERM_SIGNALED;
    CHECK_EQ_U64(test, run_brief_verdict(&slot, &bad), RUN_BRIEF_WHY_EXIT);
    CHECK_EQ_U64(test, run_brief_verdict(&slot, &good), RUN_BRIEF_WHY_OUTPUT);
    slot.has = RUN_BRIEF_HAS_CARD;
    CHECK_EQ_U64(test, run_brief_verdict(&slot, &good), 0u);
    bad = good;
    bad.output_truncated = 1u;
    CHECK_EQ_U64(test, run_brief_verdict(&slot, &bad), RUN_BRIEF_WHY_OUTPUT);
    bad = good;
    bad.stdout_chunks = 2u;
    CHECK_EQ_U64(test, run_brief_verdict(&slot, &bad), RUN_BRIEF_WHY_OUTPUT);
    slot.step = BRIEF_STEP_HEAD;
    CHECK_EQ_U64(test, run_brief_verdict(&slot, &good), RUN_BRIEF_WHY_OUTPUT);
    slot.base[0] = 'a';
    CHECK_EQ_U64(test, run_brief_verdict(&slot, &good), 0u);
    slot.step = BRIEF_STEP_RULES;
    CHECK_EQ_U64(test, run_brief_verdict(&slot, &good), RUN_BRIEF_WHY_OUTPUT);
    slot.has = RUN_BRIEF_HAS_CARD | RUN_BRIEF_HAS_RULES;
    CHECK_EQ_U64(test, run_brief_verdict(&slot, &good), 0u);
    slot.step = BRIEF_STEP_PUT;
    CHECK_EQ_U64(test, run_brief_verdict(&slot, &good), 0u);
}

static void t_only_a_noted_run_scans_and_skips_the_head(ctest_t *test) {
    static const uint8_t plain[] = {BRIEF_STEP_HEAD, BRIEF_STEP_RULES, BRIEF_STEP_STORE, BRIEF_STEP_PUT, BRIEF_STEP_PUT};
    static const uint8_t noted[] = {BRIEF_STEP_RULES, BRIEF_STEP_RULES, BRIEF_STEP_STORE, BRIEF_STEP_SCAN, BRIEF_STEP_PUT};
    run_brief_slot slot = run_brief_fresh(&good_want, 1u);
    for (uint8_t step = 0; step < sizeof plain; step++) {
        slot.step = step;
        slot.has = RUN_BRIEF_HAS_CARD | RUN_BRIEF_HAS_RULES;
        CHECK_EQ_U64(test, run_brief_next(&slot), plain[step]);
        slot.has = RUN_BRIEF_HAS_CARD | RUN_BRIEF_HAS_RULES | RUN_BRIEF_HAS_NOTE;
        CHECK_EQ_U64(test, run_brief_next(&slot), noted[step]);
    }
    slot.step = BRIEF_STEP_SCAN;
    CHECK_EQ_U64(test, run_brief_next(&slot), BRIEF_STEP_PUT);
}

static void t_a_scan_says_clean_found_or_unchecked(ctest_t *test) {
    run_brief_slot slot = run_brief_fresh(&good_want, 1u);
    proc_exited exited = {.run_id = 1u, .term_kind = PROC_TERM_EXITED};
    slot.step = BRIEF_STEP_SCAN;
    CHECK_EQ_U64(test, run_brief_verdict(&slot, &exited), 0u);
    exited.exit_code = 1;
    CHECK_EQ_U64(test, run_brief_verdict(&slot, &exited), RUN_BRIEF_WHY_SECRET);
    exited.exit_code = 2;
    CHECK_EQ_U64(test, run_brief_verdict(&slot, &exited), RUN_BRIEF_WHY_UNCHECKED);
    exited.exit_code = -1;
    CHECK_EQ_U64(test, run_brief_verdict(&slot, &exited), RUN_BRIEF_WHY_UNCHECKED);
    exited.exit_code = 0;
    exited.term_kind = PROC_TERM_SIGNALED;
    CHECK_EQ_U64(test, run_brief_verdict(&slot, &exited), RUN_BRIEF_WHY_UNCHECKED);
    exited.exit_code = 1;
    CHECK_EQ_U64(test, run_brief_verdict(&slot, &exited), RUN_BRIEF_WHY_UNCHECKED);
}

static void t_a_run_without_a_place_for_its_note_is_refused(ctest_t *test) {
    run_brief_wanted later = good_want;
    later.run_id = OTHER;
    memset(&table, 0, sizeof table);
    table.unplaced = RUN;
    CHECK_EQ_U64(test, run_brief_refusal(&table, &good_want), RUN_BRIEF_WHY_FULL);
    CHECK_EQ_U64(test, run_brief_refusal(&table, &later), 0u);
    table.notes[1].run_id = RUN;
    CHECK_EQ_U64(test, run_brief_refusal(&table, &good_want), 0u);
    CHECK(test, run_brief_note_of(&table, RUN) == &table.notes[1]);
    CHECK(test, run_brief_note_of(&table, OTHER) == NULL && run_brief_note_of(&table, 0u) == NULL);
    CHECK(test, run_brief_note_of(NULL, RUN) == NULL);
    CHECK_EQ_U64(test, run_brief_note_room(&table, RUN), 1u);
    CHECK_EQ_U64(test, run_brief_note_room(&table, OTHER), 0u);
    CHECK_EQ_U64(test, run_brief_note_room(&table, 0u), RUN_BRIEF_NOTES);
    for (uint32_t index = 0; index < RUN_BRIEF_NOTES; index++) table.notes[index].run_id = OTHER + index;
    CHECK_EQ_U64(test, run_brief_note_room(&table, OTHER + RUN_BRIEF_NOTES), RUN_BRIEF_NOTES);
}

static void t_a_step_past_the_table_ends(ctest_t *test) {
    run_brief_slot slot = {0};
    for (uint8_t step = BRIEF_STEPS;; step++) {
        slot.step = step;
        CHECK_EQ_U64(test, run_brief_next(&slot), BRIEF_STEPS);
        if (step == UINT8_MAX) break;
    }
}

CTEST_SUITE("run_brief_table",
            {"only_a_noted_run_scans_and_skips_the_head", t_only_a_noted_run_scans_and_skips_the_head},
            {"a_step_past_the_table_ends", t_a_step_past_the_table_ends},
            {"a_scan_says_clean_found_or_unchecked", t_a_scan_says_clean_found_or_unchecked},
            {"a_run_without_a_place_for_its_note_is_refused", t_a_run_without_a_place_for_its_note_is_refused},
            {"a_fresh_slot_holds_the_want", t_a_fresh_slot_holds_the_want},
            {"a_step_id_finds_its_working_slot", t_a_step_id_finds_its_working_slot},
            {"refusals_come_in_order", t_refusals_come_in_order},
            {"the_oldest_ended_slot_is_reused", t_the_oldest_ended_slot_is_reused},
            {"a_step_passes_only_with_its_output", t_a_step_passes_only_with_its_output})
