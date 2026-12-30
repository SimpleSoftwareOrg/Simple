#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/chan_sync/tests/chan_sync_bench.h"

enum { ALBUM = 5, PARTS = 2, STEPS = 5, STATUS_OK = 200 };

typedef struct part_step {
    uint16_t operation;
    const char *ref;
    const char *answer;
    uint32_t parts;
} part_step;

static const part_step STEP_ROWS[STEPS] = {
    {.operation = CHANNELS_OP_CHECK, .ref = "quota", .answer = "", .parts = 100},
    {.operation = CHANNELS_OP_SEND, .ref = "", .answer = "item1", .parts = PARTS},
    {.operation = CHANNELS_OP_SEND, .ref = "1", .answer = "item2", .parts = PARTS},
    {.operation = CHANNELS_OP_SEND, .ref = "carousel", .answer = "whole", .parts = 1},
    {.operation = CHANNELS_OP_PUBLISH_STEP, .ref = "whole", .answer = "media", .parts = 0}};

static void parts_open(ctest_t *test) {
    CHECK(test, chan_sync_bench_open());
    CHECK(test, bench_add_channel(ALBUM, ALBUM, EDITORIAL_CLASS_LISTING, EDITORIAL_CHAN_TWO_STEP));
    CHECK(test, bench_set_switch(ALBUM, 1));
    CHECK(test, bench_queue_pub(1, ALBUM, EDITORIAL_MODE_API));
}

static outcall_want parts_leave(ctest_t *test, const part_step *step) {
    outcall_want want = {0};
    channels_call_arg arg;
    CHECK(test, bench_find_output(CHANNELS_OUTCALL_WANT, 0, &want, sizeof want));
    CHECK_EQ_U64(test, want.operation, step->operation);
    memcpy(&arg, want.arg, sizeof arg);
    CHECK_EQ_MEM(test, arg.ref, arg.ref_bytes, step->ref, strlen(step->ref));
    if (step->operation != CHANNELS_OP_CHECK) CHECK(test, bench_leaves(ALBUM));
    return want;
}

static void parts_locked(ctest_t *test, const outcall_want *want, uint8_t outcome) {
    const channels_done_arg arg = {.flags = CHANNELS_DONE_FLAG_NOT_SENT};
    outcall_done done = bench_make_done(want->call, ALBUM, want->operation, outcome);
    done = bench_done_with_arg(&done, &arg);
    CHECK(test, bench_answer(&done));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_ALERT), 0);
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_QUOTA_FAILED), 0);
    CHECK(test, bench_tick(0));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_OUTCALL_WANT), 0);
}

static void parts_answered(ctest_t *test, const outcall_want *want, const part_step *step) {
    const size_t len = strlen(step->answer);
    channels_done_arg arg = {.flags = CHANNELS_DONE_FLAG_EXCHANGED, .expires_in_s = step->parts, .remote_id_bytes = len & UINT8_MAX};
    outcall_done done = bench_make_done(want->call, ALBUM, want->operation, OUTCALL_OUTCOME_OK);
    memcpy(arg.remote_id, step->answer, len);
    done.http_status = STATUS_OK;
    done = bench_done_with_arg(&done, &arg);
    CHECK(test, bench_answer(&done));
}

static outcall_want parts_after_the_lock(ctest_t *test, const outcall_want *want, const part_step *step, bool restarted) {
    parts_locked(test, want, restarted ? OUTCALL_OUTCOME_KEY_AWAY : OUTCALL_OUTCOME_KEY_LOCKED);
    if (restarted) CHECK(test, chan_sync_bench_start(2));
    CHECK(test, bench_store_seen(CHANNELS_STORE_OPEN));
    CHECK(test, bench_tick(0));
    return parts_leave(test, step);
}

static void parts_story(ctest_t *test, uint32_t locked_step, bool restarted) {
    parts_open(test);
    for (uint32_t index = 0; index < STEPS; index++) {
        outcall_want want;
        CHECK(test, bench_tick(0));
        want = parts_leave(test, &STEP_ROWS[index]);
        if (index == locked_step) want = parts_after_the_lock(test, &want, &STEP_ROWS[index], restarted);
        parts_answered(test, &want, &STEP_ROWS[index]);
    }
    CHECK_EQ_U64(test, chan_sync_waiting(chan_sync_bench_book(), ALBUM).total, 0);
    CHECK(test, bench_tick(0));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_OUTCALL_WANT), 0);
    CHECK(test, chan_sync_bench_refold());
}

static void t_locked_at_any_part_goes_on_at_that_part(ctest_t *test) {
    for (uint32_t step = 0; step < STEPS; step++) parts_story(test, step, false);
}

static void t_locked_and_restarted_goes_on_at_that_part(ctest_t *test) {
    for (uint32_t step = 0; step < STEPS; step++) parts_story(test, step, true);
}

CTEST_SUITE("chan_sync_key_parts", {"locked_at_any_part_goes_on_at_that_part", t_locked_at_any_part_goes_on_at_that_part},
            {"locked_and_restarted_goes_on_at_that_part", t_locked_and_restarted_goes_on_at_that_part})
