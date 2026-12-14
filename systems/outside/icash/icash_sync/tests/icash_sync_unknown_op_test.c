#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/outside/icash/icash_sync/tests/icash_sync_bench.h"

enum { UNKNOWN_OPS = 4, CALL_IN_FLIGHT = 21, OTHER_CALL = 22, ITEM = 77 };

static const uint16_t unknown_ops[UNKNOWN_OPS] = {ICASH_OP_GROUP_UPDATE + 1, ICASH_OP_GROUP_UPDATE + 2, 255, UINT16_MAX};

static icash_sync_sync before;
static icash_sync_sync after;

static bool idle(void) {
    if (!bench_reset()) return false;
    before = *bench_sync();
    return true;
}

static bool in_flight(void) {
    icash_arg arg = bench_arg(BENCH_EVENING, 0);
    arg.item_id = ITEM;
    if (!bench_reset() || !icash_sync_bench_started(CALL_IN_FLIGHT, ICASH_OP_RECEIPT, &arg)) return false;
    before = *bench_sync();
    return true;
}

static bool open_scene(bool busy) {
    return busy ? in_flight() : idle();
}

static const ev_fold *fold_of(uint16_t kind) {
    const ev_selector *selector = &icash_sync_module.selectors[0];
    for (uint16_t index = 0; index < selector->fold_count; index++) {
        if (selector->folds[index].kind == kind) return &selector->folds[index];
    }
    return NULL;
}

static bool replayed(uint16_t kind, const void *payload, uint32_t length) {
    const ev_fold *fold = fold_of(kind);
    ev_head head = {.len = length, .kind = kind, .seq = 90, .time_us = (int64_t)BENCH_EVENING * 1000000};
    if (fold == NULL || evcat_layout(fold->entry, payload, length) != EVCAT_VALID) return false;
    if (evcat_values(fold->entry, payload, length) == EVCAT_VALID) return false;
    after = before;
    fold->fold(&after, &head, payload);
    return memcmp(&before, &after, sizeof before) == 0;
}

static bool started_ignored(uint16_t operation) {
    icash_started started;
    memset(&started, 0, sizeof started);
    started.call = OTHER_CALL;
    started.operation = operation;
    memcpy(started.arg, &before.arg, sizeof started.arg);
    return replayed(ICASH_STARTED, &started, sizeof started);
}

static bool ended_ignored(uint16_t operation) {
    icash_ended ended;
    memset(&ended, 0, sizeof ended);
    ended.call = OTHER_CALL;
    ended.operation = operation;
    return replayed(ICASH_ENDED, &ended, sizeof ended);
}

static bool unsure_ignored(uint16_t operation) {
    icash_unsure unsure = {.change = BENCH_CHANGE, .operation = operation};
    return replayed(ICASH_UNSURE, &unsure, sizeof unsure);
}

static bool pull_again_ignored(uint16_t operation) {
    icash_pull_again again;
    icash_arg arg = bench_arg(BENCH_EVENING, 0);
    arg.item_id = ITEM + 1;
    memset(&again, 0, sizeof again);
    again.operation = operation;
    memcpy(again.arg, &arg, sizeof again.arg);
    return replayed(ICASH_PULL_AGAIN, &again, sizeof again);
}

static void t_replayed_records_of_an_unknown_operation_change_nothing(ctest_t *test) {
    for (uint32_t scene = 0; scene < 2; scene++) {
        for (uint32_t index = 0; index < UNKNOWN_OPS; index++) {
            CHECK(test, open_scene(scene == 1));
            CHECK(test, started_ignored(unknown_ops[index]));
            CHECK(test, ended_ignored(unknown_ops[index]));
            CHECK(test, unsure_ignored(unknown_ops[index]));
            CHECK(test, pull_again_ignored(unknown_ops[index]));
        }
    }
}

static evtest_rc done_of(uint32_t call, uint16_t operation) {
    outcall_done done = icash_sync_bench_outcall_done(OUTCALL_OUTCOME_OK, NULL);
    done.call = call;
    done.operation = operation;
    return icash_sync_bench_step(ICASH_OUTCALL_DONE, &done, sizeof done, false);
}

static bool same_but_the_wake(void) {
    after = *bench_sync();
    after.wake_s = before.wake_s;
    return memcmp(&before, &after, sizeof before) == 0;
}

static void t_an_outcall_done_of_an_unknown_operation_emits_nothing(ctest_t *test) {
    for (uint32_t scene = 0; scene < 2; scene++) {
        for (uint32_t index = 0; index < UNKNOWN_OPS; index++) {
            CHECK(test, open_scene(scene == 1));
            CHECK_EQ_I64(test, done_of(scene == 1 ? CALL_IN_FLIGHT : OTHER_CALL, unknown_ops[index]), EVTEST_OK);
            CHECK_EQ_U64(test, icash_sync_bench_outputs(), 0);
            CHECK(test, same_but_the_wake());
        }
    }
}

static void t_the_last_known_operation_is_taken_and_the_next_is_not(ctest_t *test) {
    icash_started started;
    const ev_fold *fold = fold_of(ICASH_STARTED);
    ev_head head = {.len = sizeof started, .kind = ICASH_STARTED, .seq = 90};
    CHECK_EQ_U64(test, ICASH_OP_GROUP_UPDATE, 10);
    CHECK_EQ_U64(test, unknown_ops[0], 11);
    CHECK(test, idle() && started_ignored(ICASH_OP_GROUP_UPDATE + 1));
    memset(&started, 0, sizeof started);
    started.call = OTHER_CALL;
    started.operation = ICASH_OP_GROUP_UPDATE;
    after = before;
    fold->fold(&after, &head, (const unsigned char *)&started);
    CHECK_EQ_U64(test, after.operation, ICASH_OP_GROUP_UPDATE);
    CHECK_EQ_U64(test, after.call, OTHER_CALL);
}

static void t_an_ended_of_the_open_call_number_ends_it_whatever_the_op(ctest_t *test) {
    icash_ended ended;
    const ev_fold *fold = fold_of(ICASH_ENDED);
    ev_head head = {.len = sizeof ended, .kind = ICASH_ENDED, .seq = 90, .time_us = (int64_t)BENCH_EVENING * 1000000};
    CHECK(test, in_flight());
    memset(&ended, 0, sizeof ended);
    ended.call = CALL_IN_FLIGHT;
    ended.operation = unknown_ops[0];
    after = before;
    fold->fold(&after, &head, (const unsigned char *)&ended);
    CHECK_EQ_U64(test, before.operation, ICASH_OP_RECEIPT);
    CHECK_EQ_U64(test, after.operation, ICASH_SYNC_OPERATION_NONE);
}

CTEST_SUITE("icash_sync_unknown_op",
            {"replayed_records_of_an_unknown_operation_change_nothing",
             t_replayed_records_of_an_unknown_operation_change_nothing},
            {"an_outcall_done_of_an_unknown_operation_emits_nothing",
             t_an_outcall_done_of_an_unknown_operation_emits_nothing},
            {"the_last_known_operation_is_taken_and_the_next_is_not",
             t_the_last_known_operation_is_taken_and_the_next_is_not},
            {"an_ended_of_the_open_call_number_ends_it_whatever_the_op",
             t_an_ended_of_the_open_call_number_ends_it_whatever_the_op})
