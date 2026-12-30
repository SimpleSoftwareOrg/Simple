#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/instagram/tests/instagram_bench.h"

static instagram_state instagram_audit_driver_state;
static instagram_state instagram_audit_driver_before;
static bench_host instagram_audit_driver_host;
static outcall_result instagram_audit_driver_result_slot;

static void instagram_audit_driver_run(const outcall_go *go_event, const outcall_answered *answer) {
    ev_head go_head = bench_make_head(CHANNELS_OUTCALL_GO, 90, 1769889600);
    ev_head ans_head = bench_make_head(CHANNELS_OUTCALL_ANSWERED, 91, 1769889601);
    outcall_answered event = *answer;
    memset(&instagram_audit_driver_state, 0, sizeof instagram_audit_driver_state);
    bench_host_fold(&instagram_2_module, &instagram_audit_driver_state, &go_head, go_event);
    memcpy(&instagram_audit_driver_before, &instagram_audit_driver_state, sizeof instagram_audit_driver_before);
    memset(&instagram_audit_driver_host, 0, sizeof instagram_audit_driver_host);
    memset(instagram_audit_driver_host.items, 0xA5, sizeof instagram_audit_driver_host.items);
    instagram_audit_driver_host.calls = &instagram_audit_driver_state.calls;
    event.body_bytes = 0;
    ans_head.len = sizeof event;
    (void)bench_host_run_handler(&instagram_audit_driver_host, &instagram_2_module, &ans_head, &event);
}

static const outcall_result *instagram_audit_driver_result(ctest_t *test) {
    size_t found = 0;
    size_t bad = 0;
    for (size_t index = 0; index < instagram_audit_driver_host.count; index++) {
        if (instagram_audit_driver_host.items[index].kind == CHANNELS_OUTCALL_RESULT) {
            memcpy(&instagram_audit_driver_result_slot, instagram_audit_driver_host.items[index].bytes,
                   sizeof instagram_audit_driver_result_slot);
            found += 1;
        }
    }
    for (size_t item_index = 0; item_index < 2u; item_index++) {
        size_t start = item_index < instagram_audit_driver_host.count
                           ? instagram_audit_driver_host.items[item_index].len : 0;
        for (size_t pos = start; pos < sizeof instagram_audit_driver_host.items[0].bytes; pos++) {
            if (instagram_audit_driver_host.items[item_index].bytes[pos] != 0xA5u) bad++;
        }
    }
    CHECK_EQ_U64(test, found, 1);
    CHECK_EQ_U64(test, bad, 0);
    CHECK_EQ_MEM(test, &instagram_audit_driver_state, sizeof instagram_audit_driver_state,
                 &instagram_audit_driver_before, sizeof instagram_audit_driver_before);
    return &instagram_audit_driver_result_slot;
}

static channels_done_arg instagram_audit_driver_done(const outcall_result *result) {
    channels_done_arg done;
    memcpy(&done, result->done_arg, sizeof done);
    return done;
}

static void instagram_audit_driver_tls_and_unreachable_exchanged(ctest_t *test) {
    static const uint8_t drivers[2] = {INSTAGRAM_DRIVER_UNREACHABLE, INSTAGRAM_DRIVER_TLS};
    outcall_go go_event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    for (size_t index = 0; index < 2u; index++) {
        outcall_answered answer = bench_make_answered(90, 0, drivers[index], 0);
        const outcall_result *result;
        channels_done_arg done;
        instagram_audit_driver_run(&go_event, &answer);
        result = instagram_audit_driver_result(test);
        done = instagram_audit_driver_done(result);
        CHECK_EQ_U64(test, result->outcome, OUTCALL_OUTCOME_UNREACHABLE);
        CHECK_EQ_U64(test, result->exchanged, 0);
        CHECK_EQ_U64(test, done.flags, CHANNELS_DONE_FLAG_NOT_SENT);
        answer = bench_make_answered(90, 200, drivers[index], 1);
        instagram_audit_driver_run(&go_event, &answer);
        result = instagram_audit_driver_result(test);
        done = instagram_audit_driver_done(result);
        CHECK_EQ_U64(test, result->outcome, OUTCALL_OUTCOME_UNKNOWN);
        CHECK_EQ_U64(test, result->exchanged, 1);
        CHECK_EQ_U64(test, done.flags, CHANNELS_DONE_FLAG_EXCHANGED);
    }
}

static void instagram_audit_driver_timeout_and_busy_exchanged(ctest_t *test) {
    static const uint8_t drivers[2] = {INSTAGRAM_DRIVER_TIMEOUT, INSTAGRAM_DRIVER_BUSY};
    static const uint8_t outcomes[2] = {OUTCALL_OUTCOME_TIMEOUT, OUTCALL_OUTCOME_LIMITED};
    outcall_go go_event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    for (size_t index = 0; index < 2u; index++) {
        outcall_answered answer = bench_make_answered(90, 0, drivers[index], 0);
        const outcall_result *result;
        channels_done_arg done;
        instagram_audit_driver_run(&go_event, &answer);
        result = instagram_audit_driver_result(test);
        done = instagram_audit_driver_done(result);
        CHECK_EQ_U64(test, result->outcome, outcomes[index]);
        CHECK_EQ_U64(test, result->exchanged, 0);
        CHECK_EQ_U64(test, done.flags, CHANNELS_DONE_FLAG_NOT_SENT);
        answer = bench_make_answered(90, 200, drivers[index], 1);
        instagram_audit_driver_run(&go_event, &answer);
        result = instagram_audit_driver_result(test);
        done = instagram_audit_driver_done(result);
        CHECK_EQ_U64(test, result->outcome, outcomes[index]);
        CHECK_EQ_U64(test, result->exchanged, 1);
        CHECK_EQ_U64(test, done.flags, CHANNELS_DONE_FLAG_EXCHANGED);
    }
}

static void instagram_audit_driver_bad_answer_exchanged(ctest_t *test) {
    outcall_go go_event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    outcall_answered answer = bench_make_answered(90, 0, INSTAGRAM_DRIVER_BAD_ANSWER, 0);
    const outcall_result *result;
    channels_done_arg done;
    instagram_audit_driver_run(&go_event, &answer);
    result = instagram_audit_driver_result(test);
    done = instagram_audit_driver_done(result);
    CHECK_EQ_U64(test, result->outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, result->exchanged, 0);
    CHECK_EQ_U64(test, done.flags, CHANNELS_DONE_FLAG_NOT_SENT);
    answer = bench_make_answered(90, 200, INSTAGRAM_DRIVER_BAD_ANSWER, 1);
    instagram_audit_driver_run(&go_event, &answer);
    result = instagram_audit_driver_result(test);
    done = instagram_audit_driver_done(result);
    CHECK_EQ_U64(test, result->outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, result->exchanged, 1);
    CHECK_EQ_U64(test, done.flags, CHANNELS_DONE_FLAG_EXCHANGED);
}

static void instagram_audit_driver_too_large_and_no_room_on_send(ctest_t *test) {
    static const uint8_t drivers[2] = {INSTAGRAM_DRIVER_TOO_LARGE, INSTAGRAM_DRIVER_NO_ROOM};
    outcall_go go_event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    for (size_t index = 0; index < 2u; index++) {
        outcall_answered answer = bench_make_answered(90, 200, drivers[index], 0);
        const outcall_result *result;
        channels_done_arg done;
        instagram_audit_driver_run(&go_event, &answer);
        result = instagram_audit_driver_result(test);
        done = instagram_audit_driver_done(result);
        CHECK_EQ_U64(test, result->outcome, OUTCALL_OUTCOME_TOO_LARGE);
        CHECK_EQ_U64(test, result->exchanged, 0);
        CHECK_EQ_U64(test, done.flags, CHANNELS_DONE_FLAG_NOT_SENT);
        answer = bench_make_answered(90, 200, drivers[index], 1);
        instagram_audit_driver_run(&go_event, &answer);
        result = instagram_audit_driver_result(test);
        done = instagram_audit_driver_done(result);
        CHECK_EQ_U64(test, result->outcome, OUTCALL_OUTCOME_TOO_LARGE);
        CHECK_EQ_U64(test, result->exchanged, 1);
        CHECK_EQ_U64(test, done.flags, CHANNELS_DONE_FLAG_EXCHANGED);
    }
}

static void instagram_audit_driver_publish_step_two_exchanged_not_clean(ctest_t *test) {
    static const uint8_t drivers[2] = {INSTAGRAM_DRIVER_TOO_LARGE, INSTAGRAM_DRIVER_NO_ROOM};
    outcall_go go_event = bench_make_go(CHANNELS_OP_PUBLISH_STEP, CHANNELS_STEP_PUBLISH, "ctr_1");
    for (size_t index = 0; index < 2u; index++) {
        outcall_answered answer = bench_make_answered(90, 200, drivers[index], 1);
        const outcall_result *result;
        channels_done_arg done;
        instagram_audit_driver_run(&go_event, &answer);
        result = instagram_audit_driver_result(test);
        done = instagram_audit_driver_done(result);
        CHECK_EQ_U64(test, result->outcome, OUTCALL_OUTCOME_BAD_ANSWER);
        CHECK_EQ_U64(test, result->exchanged, 1);
        CHECK_EQ_U64(test, done.flags, CHANNELS_DONE_FLAG_EXCHANGED);
        answer = bench_make_answered(90, 200, drivers[index], 0);
        instagram_audit_driver_run(&go_event, &answer);
        result = instagram_audit_driver_result(test);
        done = instagram_audit_driver_done(result);
        CHECK_EQ_U64(test, result->outcome, OUTCALL_OUTCOME_TOO_LARGE);
        CHECK_EQ_U64(test, result->exchanged, 0);
        CHECK_EQ_U64(test, done.flags, CHANNELS_DONE_FLAG_NOT_SENT);
    }
}

static void instagram_audit_driver_no_secret_forces_not_sent(ctest_t *test) {
    outcall_go go_event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    outcall_answered answer = bench_make_answered(90, 200, INSTAGRAM_DRIVER_NO_SECRET, 1);
    const outcall_result *result;
    channels_done_arg done;
    instagram_audit_driver_run(&go_event, &answer);
    result = instagram_audit_driver_result(test);
    done = instagram_audit_driver_done(result);
    CHECK_EQ_U64(test, result->outcome, OUTCALL_OUTCOME_NOT_CONFIGURED);
    CHECK_EQ_U64(test, result->exchanged, 0);
    CHECK_EQ_U64(test, done.flags, CHANNELS_DONE_FLAG_NOT_SENT);
}

static void instagram_audit_driver_again_and_unknown_force_exchanged(ctest_t *test) {
    outcall_go go_event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    outcall_answered answer = bench_make_answered(90, 0, INSTAGRAM_DRIVER_AGAIN, 0);
    const outcall_result *result;
    channels_done_arg done;
    instagram_audit_driver_run(&go_event, &answer);
    result = instagram_audit_driver_result(test);
    done = instagram_audit_driver_done(result);
    CHECK_EQ_U64(test, result->outcome, OUTCALL_OUTCOME_UNKNOWN);
    CHECK_EQ_U64(test, result->exchanged, 1);
    CHECK_EQ_U64(test, done.flags, CHANNELS_DONE_FLAG_EXCHANGED);
    answer = bench_make_answered(90, 0, 10, 0);
    instagram_audit_driver_run(&go_event, &answer);
    result = instagram_audit_driver_result(test);
    done = instagram_audit_driver_done(result);
    CHECK_EQ_U64(test, result->outcome, OUTCALL_OUTCOME_UNKNOWN);
    CHECK_EQ_U64(test, result->exchanged, 1);
    CHECK_EQ_U64(test, done.flags, CHANNELS_DONE_FLAG_EXCHANGED);
}

CTEST_SUITE("instagram_audit_answer_driver",
            {"tls_and_unreachable_exchanged", instagram_audit_driver_tls_and_unreachable_exchanged},
            {"timeout_and_busy_exchanged", instagram_audit_driver_timeout_and_busy_exchanged},
            {"bad_answer_exchanged", instagram_audit_driver_bad_answer_exchanged},
            {"too_large_and_no_room_on_send", instagram_audit_driver_too_large_and_no_room_on_send},
            {"publish_step_two_exchanged_not_clean",
             instagram_audit_driver_publish_step_two_exchanged_not_clean},
            {"no_secret_forces_not_sent", instagram_audit_driver_no_secret_forces_not_sent},
            {"again_and_unknown_force_exchanged",
             instagram_audit_driver_again_and_unknown_force_exchanged})
