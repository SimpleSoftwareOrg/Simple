#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/instagram/tests/instagram_bench.h"

static instagram_state instagram_audit_drop_state;
static instagram_state instagram_audit_drop_before;
static bench_host instagram_audit_drop_host;

static void instagram_audit_drop_run(const outcall_go *go_event, const outcall_answered *answer,
                                     const char *body, uint8_t flags) {
    ev_head go_head = bench_make_head(CHANNELS_OUTCALL_GO, 90, 1769889600);
    ev_head ans_head = bench_make_head(CHANNELS_OUTCALL_ANSWERED, 91, 1769889601);
    outcall_answered event = *answer;
    memset(&instagram_audit_drop_state, 0, sizeof instagram_audit_drop_state);
    if (go_event != NULL) bench_host_fold(&instagram_2_module, &instagram_audit_drop_state, &go_head, go_event);
    memcpy(&instagram_audit_drop_before, &instagram_audit_drop_state, sizeof instagram_audit_drop_before);
    memset(&instagram_audit_drop_host, 0, sizeof instagram_audit_drop_host);
    memset(instagram_audit_drop_host.items, 0xA5, sizeof instagram_audit_drop_host.items);
    instagram_audit_drop_host.calls = (flags & 1u) != 0 ? NULL : &instagram_audit_drop_state.calls;
    instagram_audit_drop_host.scratch_bytes = (flags & 2u) != 0 ? 64u : 0u;
    if (body != NULL) instagram_audit_drop_host.tail = core_str_from_cstr(body);
    event.body_bytes = posting_media_to_u32(instagram_audit_drop_host.tail.len);
    if ((flags & 4u) != 0) event.body_bytes += 4u;
    if ((flags & 8u) != 0) event.in_blob = 1;
    ans_head.len = sizeof event;
    (void)bench_host_run_handler(&instagram_audit_drop_host, &instagram_2_module, &ans_head, &event);
}

static void instagram_audit_drop_expect_none(ctest_t *test) {
    size_t changed = 0;
    for (size_t item_index = 0; item_index < 2u; item_index++) {
        for (size_t pos = 0; pos < sizeof instagram_audit_drop_host.items[0].bytes; pos++) {
            if (instagram_audit_drop_host.items[item_index].bytes[pos] != 0xA5u) changed++;
        }
    }
    CHECK_EQ_U64(test, instagram_audit_drop_host.count, 0);
    CHECK_EQ_U64(test, changed, 0);
    CHECK_EQ_MEM(test, &instagram_audit_drop_state, sizeof instagram_audit_drop_state,
                 &instagram_audit_drop_before, sizeof instagram_audit_drop_before);
}

static void instagram_audit_drop_expect_bad_answer(ctest_t *test) {
    outcall_result result;
    channels_done_arg done;
    CHECK_EQ_U64(test, instagram_audit_drop_host.count, 1);
    CHECK_EQ_U64(test, instagram_audit_drop_host.items[0].kind, CHANNELS_OUTCALL_RESULT);
    CHECK_EQ_U64(test, instagram_audit_drop_host.items[0].len, sizeof result);
    memcpy(&result, instagram_audit_drop_host.items[0].bytes, sizeof result);
    memcpy(&done, result.done_arg, sizeof done);
    CHECK_EQ_U64(test, result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, result.exchanged, 1);
    CHECK_EQ_U64(test, done.flags, CHANNELS_DONE_FLAG_EXCHANGED);
    CHECK_EQ_MEM(test, &instagram_audit_drop_state, sizeof instagram_audit_drop_state,
                 &instagram_audit_drop_before, sizeof instagram_audit_drop_before);
}

static void instagram_audit_drop_null_calls_answered(ctest_t *test) {
    outcall_go go_event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    outcall_answered answer = bench_make_answered(90, 200, INSTAGRAM_DRIVER_ANSWERED, 1);
    instagram_audit_drop_run(&go_event, &answer, "{\"id\":\"a\"}", 1u);
    instagram_audit_drop_expect_none(test);
}

static void instagram_audit_drop_zero_go_seq_answered(ctest_t *test) {
    outcall_go go_event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    outcall_answered answer = bench_make_answered(0, 200, INSTAGRAM_DRIVER_ANSWERED, 1);
    instagram_audit_drop_run(&go_event, &answer, "{\"id\":\"a\"}", 0u);
    instagram_audit_drop_expect_none(test);
}

static void instagram_audit_drop_unknown_go_seq_answered(ctest_t *test) {
    outcall_go go_event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    outcall_answered answer = bench_make_answered(999, 200, INSTAGRAM_DRIVER_ANSWERED, 1);
    instagram_audit_drop_run(&go_event, &answer, "{\"id\":\"a\"}", 0u);
    instagram_audit_drop_expect_none(test);
}

static void instagram_audit_drop_short_scratch_answered(ctest_t *test) {
    outcall_go go_event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    outcall_answered answer = bench_make_answered(90, 200, INSTAGRAM_DRIVER_ANSWERED, 1);
    instagram_audit_drop_run(&go_event, &answer, "{\"id\":\"a\"}", 2u);
    instagram_audit_drop_expect_none(test);
}

static void instagram_audit_drop_body_shorter_than_body_bytes(ctest_t *test) {
    outcall_go go_event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    outcall_answered answer = bench_make_answered(90, 200, INSTAGRAM_DRIVER_ANSWERED, 1);
    instagram_audit_drop_run(&go_event, &answer, "{}", 4u);
    instagram_audit_drop_expect_bad_answer(test);
}

static void instagram_audit_drop_missing_blob_answered(ctest_t *test) {
    outcall_go go_event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    outcall_answered answer = bench_make_answered(90, 200, INSTAGRAM_DRIVER_ANSWERED, 1);
    instagram_audit_drop_run(&go_event, &answer, "{\"id\":\"a\"}", 8u);
    instagram_audit_drop_expect_bad_answer(test);
}

CTEST_SUITE("instagram_audit_module_drop",
            {"null_calls_answered", instagram_audit_drop_null_calls_answered},
            {"zero_go_seq_answered", instagram_audit_drop_zero_go_seq_answered},
            {"unknown_go_seq_answered", instagram_audit_drop_unknown_go_seq_answered},
            {"short_scratch_answered", instagram_audit_drop_short_scratch_answered},
            {"body_shorter_than_body_bytes", instagram_audit_drop_body_shorter_than_body_bytes},
            {"missing_blob_answered", instagram_audit_drop_missing_blob_answered})
