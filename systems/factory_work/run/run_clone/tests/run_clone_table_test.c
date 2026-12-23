#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_clone/run_clone.h"

static const char hash_one[] = "0123456789abcdef0123456789abcdef01234567";
static const char hash_two[] = "89abcdef0123456789abcdef0123456789abcdef";
static run_clone_table table;

static run_clone_wanted want_of(uint64_t run_id, const char *base) {
    run_clone_wanted want = {.run_id = run_id, .task_id = 3u, .wall_limit_ms = 60000u};
    if (base != NULL) memcpy(want.base, base, RUN_CLONE_HEX);
    return want;
}

static void fill_working(void) {
    memset(&table, 0, sizeof table);
    for (uint32_t index = 0; index < RUN_CLONE_SLOTS; index++) {
        table.slots[index] = (run_clone_slot){.run_id = 100u + index, .age = index + 1u, .state = RUN_CLONE_SLOT_WORKING};
    }
}

static void t_the_room_prefers_free_then_the_oldest_ended(ctest_t *test) {
    memset(&table, 0, sizeof table);
    CHECK_EQ_U64(test, run_clone_room(&table), 0u);
    fill_working();
    CHECK_EQ_U64(test, run_clone_room(&table), RUN_CLONE_SLOTS);
    table.slots[2].state = RUN_CLONE_SLOT_DONE;
    table.slots[2].age = 7u;
    table.slots[6].state = RUN_CLONE_SLOT_FAILED;
    table.slots[6].age = 3u;
    CHECK_EQ_U64(test, run_clone_room(&table), 6u);
    table.slots[5].state = RUN_CLONE_SLOT_FREE;
    CHECK_EQ_U64(test, run_clone_room(&table), 5u);
    CHECK_EQ_U64(test, run_clone_room(NULL), RUN_CLONE_SLOTS);
}

static void t_a_want_is_refused_for_three_reasons(ctest_t *test) {
    run_clone_wanted want = want_of(900u, NULL);
    memset(&table, 0, sizeof table);
    CHECK_EQ_U64(test, run_clone_refusal(&table, &want), 0u);
    want = want_of(0u, NULL);
    CHECK_EQ_U64(test, run_clone_refusal(&table, &want), RUN_CLONE_WHY_BAD);
    want = want_of(72057594037927936u, NULL);
    CHECK_EQ_U64(test, run_clone_refusal(&table, &want), RUN_CLONE_WHY_BAD);
    want = want_of(900u, "0123456789ABCDEF0123456789abcdef01234567");
    CHECK_EQ_U64(test, run_clone_refusal(&table, &want), RUN_CLONE_WHY_BAD);
    want = want_of(900u, hash_one);
    CHECK_EQ_U64(test, run_clone_refusal(&table, &want), 0u);
    fill_working();
    CHECK_EQ_U64(test, run_clone_refusal(&table, &want), RUN_CLONE_WHY_FULL);
    want = want_of(103u, NULL);
    CHECK_EQ_U64(test, run_clone_refusal(&table, &want), RUN_CLONE_WHY_TAKEN);
    table.slots[3].state = RUN_CLONE_SLOT_FAILED;
    CHECK_EQ_U64(test, run_clone_refusal(&table, &want), RUN_CLONE_WHY_TAKEN);
    want = want_of(900u, NULL);
    CHECK_EQ_U64(test, run_clone_refusal(NULL, &want), RUN_CLONE_WHY_FULL);
}

static void t_the_verdict_reads_the_step(ctest_t *test) {
    run_clone_wanted want = want_of(900u, hash_one);
    run_clone_slot slot = run_clone_fresh(&want, 1u);
    proc_exited good = {.run_id = 1u, .term_kind = PROC_TERM_EXITED};
    proc_exited bad = {.run_id = 1u, .exit_code = 128, .term_kind = PROC_TERM_EXITED};
    proc_exited signalled = {.run_id = 1u, .term_kind = PROC_TERM_EXITED + 1u};
    CHECK_EQ_U64(test, run_clone_verdict(&slot, &good), 0u);
    CHECK_EQ_U64(test, run_clone_verdict(&slot, &bad), RUN_CLONE_WHY_EXIT);
    CHECK_EQ_U64(test, run_clone_verdict(&slot, &signalled), RUN_CLONE_WHY_EXIT);
    slot.step = CLONE_STEP_BASE;
    CHECK_EQ_U64(test, run_clone_verdict(&slot, &good), RUN_CLONE_WHY_OUTPUT);
    memcpy(slot.base, hash_two, RUN_CLONE_HEX);
    CHECK_EQ_U64(test, run_clone_verdict(&slot, &good), RUN_CLONE_WHY_MISMATCH);
    memcpy(slot.base, hash_one, RUN_CLONE_HEX);
    CHECK_EQ_U64(test, run_clone_verdict(&slot, &good), 0u);
    slot.step = CLONE_STEP_SIZE;
    CHECK_EQ_U64(test, run_clone_verdict(&slot, &good), RUN_CLONE_WHY_OUTPUT);
    slot.sized = 1u;
    CHECK_EQ_U64(test, run_clone_verdict(&slot, &good), 0u);
    slot.step = CLONE_STEP_APPLY;
    CHECK_EQ_U64(test, run_clone_verdict(&slot, &bad), RUN_CLONE_WHY_DIFFERENT);
    CHECK_EQ_U64(test, run_clone_verdict(&slot, &good), 0u);
    slot.step = CLONE_STEP_DIFF;
    CHECK_EQ_U64(test, run_clone_verdict(&slot, &bad), RUN_CLONE_WHY_EXIT);
}

static void t_follow_room_and_diff_verdict(ctest_t *test) {
    run_clone_follow follow = {.run_id = 10u};
    run_clone_wanted want = want_of(500u, NULL);
    memset(&table, 0, sizeof table);
    CHECK_EQ_U64(test, run_clone_follow_room(&table, 50u), 0u);
    for (uint32_t index = 0; index < RUN_CLONE_SLOTS; index++) table.follows[index].run_id = 200u + index;
    table.follows[3].run_id = 100u;
    CHECK_EQ_U64(test, run_clone_follow_room(&table, 500u), RUN_CLONE_SLOTS);
    CHECK_EQ_U64(test, run_clone_follow_room(&table, 206u), 6u);
    table.unplaced = 500u;
    CHECK_EQ_U64(test, run_clone_refusal(&table, &want), RUN_CLONE_WHY_FULL);
    want = want_of(206u, NULL);
    CHECK_EQ_U64(test, run_clone_refusal(&table, &want), 0u);
    want = want_of(501u, NULL);
    CHECK_EQ_U64(test, run_clone_refusal(&table, &want), 0u);
    table.follows[1].run_id = 0u;
    CHECK_EQ_U64(test, run_clone_follow_room(&table, 206u), 6u);
    CHECK_EQ_U64(test, run_clone_follow_room(&table, 999u), 1u);
    CHECK_EQ_U64(test, run_clone_diff_verdict(NULL), RUN_CLONE_WHY_DIFFERENT);
    CHECK_EQ_U64(test, run_clone_diff_verdict(&follow), RUN_CLONE_WHY_DIFFERENT);
    follow.same = 1u;
    follow.pieces = 1u;
    CHECK_EQ_U64(test, run_clone_diff_verdict(&follow), 0u);
    follow.pieces = 2u;
    CHECK_EQ_U64(test, run_clone_diff_verdict(&follow), RUN_CLONE_WHY_PIECES);
}

static void t_a_step_id_finds_its_working_slot(ctest_t *test) {
    uint64_t switch_id = clone_step_id(104u, CLONE_STEP_SWITCH);
    fill_working();
    table.slots[4].step = CLONE_STEP_SWITCH;
    CHECK_EQ_U64(test, run_clone_index(&table, 104u), 4u);
    CHECK_EQ_U64(test, run_clone_step_index(&table, switch_id), 4u);
    CHECK_EQ_U64(test, run_clone_step_index(&table, clone_step_id(104u, CLONE_STEP_SPARSE)), RUN_CLONE_SLOTS);
    CHECK_EQ_U64(test, run_clone_step_index(&table, 104u), RUN_CLONE_SLOTS);
    CHECK_EQ_U64(test, run_clone_step_index(&table, clone_step_id(999u, CLONE_STEP_COPY)), RUN_CLONE_SLOTS);
    table.slots[4].state = RUN_CLONE_SLOT_FAILED;
    CHECK_EQ_U64(test, run_clone_step_index(&table, switch_id), RUN_CLONE_SLOTS);
    CHECK_EQ_U64(test, run_clone_index(&table, 104u), 4u);
    CHECK_EQ_U64(test, run_clone_step_index(NULL, switch_id), RUN_CLONE_SLOTS);
    CHECK_EQ_U64(test, run_clone_index(NULL, 104u), RUN_CLONE_SLOTS);
}

static void t_a_fresh_slot_keeps_the_ask(ctest_t *test) {
    run_clone_wanted plain = want_of(900u, NULL);
    run_clone_wanted asked = want_of(901u, hash_one);
    run_clone_slot slot = run_clone_fresh(&asked, 5u);
    CHECK_EQ_U64(test, slot.run_id, 901u);
    CHECK_EQ_U64(test, slot.task_id, 3u);
    CHECK_EQ_U64(test, slot.age, 5u);
    CHECK_EQ_U64(test, slot.wall_limit_ms, 60000u);
    CHECK_EQ_U64(test, slot.state, RUN_CLONE_SLOT_WORKING);
    CHECK_EQ_U64(test, slot.step, CLONE_STEP_COPY);
    CHECK(test, run_clone_has_asked(&slot));
    CHECK_EQ_MEM(test, slot.asked, RUN_CLONE_HEX, hash_one, RUN_CLONE_HEX);
    slot = run_clone_fresh(&plain, 6u);
    CHECK(test, !run_clone_has_asked(&slot));
    CHECK(test, run_clone_asked_ok(&plain));
    CHECK(test, run_clone_asked_ok(&asked));
    plain.base[RUN_CLONE_HEX - 1] = 'a';
    CHECK(test, !run_clone_asked_ok(&plain));
}

CTEST_SUITE("run_clone_table",
            {"the_room_prefers_free_then_the_oldest_ended", t_the_room_prefers_free_then_the_oldest_ended},
            {"a_want_is_refused_for_three_reasons", t_a_want_is_refused_for_three_reasons},
            {"the_verdict_reads_the_step", t_the_verdict_reads_the_step},
            {"a_step_id_finds_its_working_slot", t_a_step_id_finds_its_working_slot},
            {"a_fresh_slot_keeps_the_ask", t_a_fresh_slot_keeps_the_ask},
            {"follow_room_and_diff_verdict", t_follow_room_and_diff_verdict})
