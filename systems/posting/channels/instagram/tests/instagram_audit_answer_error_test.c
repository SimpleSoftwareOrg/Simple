#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/instagram/tests/instagram_bench.h"

static instagram_state instagram_audit_error_state;
static instagram_state instagram_audit_error_before;
static bench_host instagram_audit_error_host;
static outcall_result instagram_audit_error_result_slot;

static void instagram_audit_error_run(const posting_content_state *content, const outcall_go *go_event,
                                      const outcall_answered *answer, const char *body_text) {
    ev_head go_head = bench_make_head(CHANNELS_OUTCALL_GO, 90, 1769889600);
    ev_head ans_head = bench_make_head(CHANNELS_OUTCALL_ANSWERED, 91, 1769889601);
    outcall_answered event = *answer;
    memset(&instagram_audit_error_state, 0, sizeof instagram_audit_error_state);
    bench_host_fold(&instagram_2_module, &instagram_audit_error_state, &go_head, go_event);
    memcpy(&instagram_audit_error_before, &instagram_audit_error_state, sizeof instagram_audit_error_before);
    memset(&instagram_audit_error_host, 0, sizeof instagram_audit_error_host);
    memset(instagram_audit_error_host.items, 0xA5, sizeof instagram_audit_error_host.items);
    instagram_audit_error_host.content = content;
    instagram_audit_error_host.calls = &instagram_audit_error_state.calls;
    if (body_text != NULL) instagram_audit_error_host.tail = core_str_from_cstr(body_text);
    event.body_bytes = posting_media_to_u32(instagram_audit_error_host.tail.len);
    ans_head.len = sizeof event;
    (void)bench_host_run_handler(&instagram_audit_error_host, &instagram_2_module, &ans_head, &event);
}

static const outcall_result *instagram_audit_error_result(ctest_t *test) {
    size_t found = 0;
    size_t bad = 0;
    for (size_t index = 0; index < instagram_audit_error_host.count; index++) {
        if (instagram_audit_error_host.items[index].kind == CHANNELS_OUTCALL_RESULT) {
            memcpy(&instagram_audit_error_result_slot, instagram_audit_error_host.items[index].bytes,
                   sizeof instagram_audit_error_result_slot);
            found += 1;
        }
    }
    for (size_t item_index = 0; item_index < 2u; item_index++) {
        size_t start = item_index < instagram_audit_error_host.count
                           ? instagram_audit_error_host.items[item_index].len
                           : 0;
        for (size_t pos = start; pos < sizeof instagram_audit_error_host.items[0].bytes; pos++) {
            if (instagram_audit_error_host.items[item_index].bytes[pos] != 0xA5u) bad++;
        }
    }
    CHECK_EQ_U64(test, found, 1);
    CHECK_EQ_U64(test, bad, 0);
    CHECK_EQ_MEM(test, &instagram_audit_error_state, sizeof instagram_audit_error_state,
                 &instagram_audit_error_before, sizeof instagram_audit_error_before);
    return &instagram_audit_error_result_slot;
}

static channels_done_arg instagram_audit_error_done(const outcall_result *result) {
    channels_done_arg done;
    memcpy(&done, result->done_arg, sizeof done);
    return done;
}

static void instagram_audit_error_code_190_unauthorized(ctest_t *test) {
    outcall_go go_event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    outcall_answered answer = bench_make_answered(90, 400, INSTAGRAM_DRIVER_ANSWERED, 1);
    const outcall_result *result;
    channels_done_arg done;
    instagram_audit_error_run(NULL, &go_event, &answer, "{\"error\":{\"code\":190,\"message\":\"Token\"}}");
    result = instagram_audit_error_result(test);
    done = instagram_audit_error_done(result);
    CHECK_EQ_U64(test, result->outcome, OUTCALL_OUTCOME_UNAUTHORIZED);
    CHECK_EQ_U64(test, result->exchanged, 1);
    CHECK_EQ_U64(test, result->http_status, 400);
    CHECK_EQ_U64(test, done.flags, CHANNELS_DONE_FLAG_EXCHANGED);
    CHECK_EQ_U64(test, done.error_code, 190);
    CHECK_EQ_U64(test, instagram_audit_error_host.count, 1);
}

static void instagram_audit_error_rate_limit_codes(ctest_t *test) {
    static const char *const bodies[5] = {
        "{\"error\":{\"code\":4}}",
        "{\"error\":{\"code\":17}}",
        "{\"error\":{\"code\":32}}",
        "{\"error\":{\"code\":613}}",
        "{\"error\":{\"code\":9,\"error_subcode\":2207042}}"
    };
    outcall_go go_event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    outcall_answered answer = bench_make_answered(90, 400, INSTAGRAM_DRIVER_ANSWERED, 1);
    for (size_t index = 0; index < 5u; index++) {
        const outcall_result *result;
        channels_done_arg done;
        instagram_audit_error_run(NULL, &go_event, &answer, bodies[index]);
        result = instagram_audit_error_result(test);
        done = instagram_audit_error_done(result);
        CHECK_EQ_U64(test, result->outcome, OUTCALL_OUTCOME_LIMITED);
        CHECK_EQ_U64(test, result->exchanged, 1);
        CHECK_EQ_U64(test, done.flags, CHANNELS_DONE_FLAG_EXCHANGED);
    }
}

static void instagram_audit_error_code_9_needs_day_subcode(ctest_t *test) {
    outcall_go go_event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    outcall_answered answer = bench_make_answered(90, 400, INSTAGRAM_DRIVER_ANSWERED, 1);
    const outcall_result *result;
    instagram_audit_error_run(NULL, &go_event, &answer, "{\"error\":{\"code\":9}}");
    result = instagram_audit_error_result(test);
    CHECK_EQ_U64(test, result->outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    instagram_audit_error_run(NULL, &go_event, &answer, "{\"error\":{\"code\":9,\"error_subcode\":1}}");
    result = instagram_audit_error_result(test);
    CHECK_EQ_U64(test, result->outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    instagram_audit_error_run(NULL, &go_event, &answer,
        "{\"error\":{\"code\":9,\"error_subcode\":2207042}}");
    result = instagram_audit_error_result(test);
    CHECK_EQ_U64(test, result->outcome, OUTCALL_OUTCOME_LIMITED);
}

static void instagram_audit_error_http_429_limited(ctest_t *test) {
    outcall_go go_event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    outcall_answered answer = bench_make_answered(90, 429, INSTAGRAM_DRIVER_ANSWERED, 1);
    const outcall_result *result;
    channels_done_arg done;
    instagram_audit_error_run(NULL, &go_event, &answer, "{}");
    result = instagram_audit_error_result(test);
    done = instagram_audit_error_done(result);
    CHECK_EQ_U64(test, result->outcome, OUTCALL_OUTCOME_LIMITED);
    CHECK_EQ_U64(test, result->exchanged, 1);
    CHECK_EQ_U64(test, result->http_status, 429);
    CHECK_EQ_U64(test, done.flags, CHANNELS_DONE_FLAG_EXCHANGED);
    CHECK_EQ_U64(test, done.error_code, 0);
}

static void instagram_audit_error_auth_permission_codes(ctest_t *test) {
    static const char *const bodies[3] = {
        "{\"error\":{\"code\":10}}",
        "{\"error\":{\"code\":200}}",
        "{\"error\":{\"code\":299}}"
    };
    outcall_go go_event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    outcall_answered answer = bench_make_answered(90, 400, INSTAGRAM_DRIVER_ANSWERED, 1);
    for (size_t index = 0; index < 3u; index++) {
        const outcall_result *result;
        channels_done_arg done;
        instagram_audit_error_run(NULL, &go_event, &answer, bodies[index]);
        result = instagram_audit_error_result(test);
        done = instagram_audit_error_done(result);
        CHECK_EQ_U64(test, result->outcome, OUTCALL_OUTCOME_UNAUTHORIZED);
        CHECK_EQ_U64(test, result->exchanged, 1);
        CHECK_EQ_U64(test, done.flags, CHANNELS_DONE_FLAG_EXCHANGED);
    }
}

static void instagram_audit_error_not_ready_publish_step_limited(ctest_t *test) {
    outcall_go go_event = bench_make_go(CHANNELS_OP_PUBLISH_STEP, CHANNELS_STEP_PUBLISH, "ctr_1");
    outcall_answered answer = bench_make_answered(90, 400, INSTAGRAM_DRIVER_ANSWERED, 1);
    const outcall_result *result;
    channels_done_arg done;
    instagram_audit_error_run(NULL, &go_event, &answer, "{\"error\":{\"code\":9007}}");
    result = instagram_audit_error_result(test);
    done = instagram_audit_error_done(result);
    CHECK_EQ_U64(test, result->outcome, OUTCALL_OUTCOME_LIMITED);
    CHECK_EQ_U64(test, done.error_code, 9007);
    instagram_audit_error_run(NULL, &go_event, &answer,
        "{\"error\":{\"code\":99,\"error_subcode\":2207027}}");
    result = instagram_audit_error_result(test);
    CHECK_EQ_U64(test, result->outcome, OUTCALL_OUTCOME_LIMITED);
}

static void instagram_audit_error_not_ready_on_send_step_bad_answer(ctest_t *test) {
    outcall_go go_event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    outcall_answered answer = bench_make_answered(90, 400, INSTAGRAM_DRIVER_ANSWERED, 1);
    const outcall_result *result;
    instagram_audit_error_run(NULL, &go_event, &answer, "{\"error\":{\"code\":9007}}");
    result = instagram_audit_error_result(test);
    CHECK_EQ_U64(test, result->outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    instagram_audit_error_run(NULL, &go_event, &answer,
        "{\"error\":{\"code\":99,\"error_subcode\":2207027}}");
    result = instagram_audit_error_result(test);
    CHECK_EQ_U64(test, result->outcome, OUTCALL_OUTCOME_BAD_ANSWER);
}

static void instagram_audit_error_temp_codes_unknown(ctest_t *test) {
    static const char *const bodies[2] = {
        "{\"error\":{\"code\":1}}",
        "{\"error\":{\"code\":2}}"
    };
    outcall_go go_event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    outcall_answered answer = bench_make_answered(90, 400, INSTAGRAM_DRIVER_ANSWERED, 1);
    for (size_t index = 0; index < 2u; index++) {
        const outcall_result *result;
        channels_done_arg done;
        instagram_audit_error_run(NULL, &go_event, &answer, bodies[index]);
        result = instagram_audit_error_result(test);
        done = instagram_audit_error_done(result);
        CHECK_EQ_U64(test, result->outcome, OUTCALL_OUTCOME_UNKNOWN);
        CHECK_EQ_U64(test, result->exchanged, 1);
        CHECK_EQ_U64(test, done.flags, CHANNELS_DONE_FLAG_EXCHANGED);
    }
}

static void instagram_audit_error_http_5xx_unknown(ctest_t *test) {
    outcall_go go_event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    outcall_answered answer = bench_make_answered(90, 500, INSTAGRAM_DRIVER_ANSWERED, 1);
    const outcall_result *result;
    instagram_audit_error_run(NULL, &go_event, &answer, "gateway");
    result = instagram_audit_error_result(test);
    CHECK_EQ_U64(test, result->outcome, OUTCALL_OUTCOME_UNKNOWN);
    answer = bench_make_answered(90, 503, INSTAGRAM_DRIVER_ANSWERED, 1);
    instagram_audit_error_run(NULL, &go_event, &answer, "{\"error\":{\"code\":100}}");
    result = instagram_audit_error_result(test);
    CHECK_EQ_U64(test, result->outcome, OUTCALL_OUTCOME_UNKNOWN);
    CHECK_EQ_U64(test, result->exchanged, 1);
}

static void instagram_audit_error_content_refused_codes(ctest_t *test) {
    static const char *const bodies[2] = {
        "{\"error\":{\"code\":100}}",
        "{\"error\":{\"code\":36003}}"
    };
    static const uint32_t codes[2] = {100u, 36003u};
    outcall_go go_event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    outcall_answered answer = bench_make_answered(90, 400, INSTAGRAM_DRIVER_ANSWERED, 1);
    for (size_t index = 0; index < 2u; index++) {
        const outcall_result *result;
        channels_done_arg done;
        instagram_audit_error_run(NULL, &go_event, &answer, bodies[index]);
        result = instagram_audit_error_result(test);
        done = instagram_audit_error_done(result);
        CHECK_EQ_U64(test, result->outcome, OUTCALL_OUTCOME_REFUSED);
        CHECK_EQ_U64(test, result->exchanged, 1);
        CHECK_EQ_U64(test, done.flags, CHANNELS_DONE_FLAG_EXCHANGED);
        CHECK_EQ_U64(test, done.error_code, codes[index]);
        CHECK_EQ_U64(test, instagram_audit_error_host.count, 1);
    }
}

static void instagram_audit_error_refused_message_emits_text(ctest_t *test) {
    outcall_go go_event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    outcall_answered answer = bench_make_answered(90, 400, INSTAGRAM_DRIVER_ANSWERED, 1);
    channels_refusal_text refusal;
    const outcall_result *result;
    channels_done_arg done;
    instagram_audit_error_run(NULL, &go_event, &answer,
        "{\"error\":{\"code\":100,\"message\":\"Bad\\nimage\"}}");
    result = instagram_audit_error_result(test);
    done = instagram_audit_error_done(result);
    CHECK_EQ_U64(test, instagram_audit_error_host.count, 2);
    CHECK_EQ_U64(test, instagram_audit_error_host.items[0].kind, CHANNELS_REFUSAL_TEXT);
    CHECK_EQ_U64(test, instagram_audit_error_host.items[1].kind, CHANNELS_OUTCALL_RESULT);
    memcpy(&refusal, instagram_audit_error_host.items[0].bytes, sizeof refusal);
    CHECK_EQ_U64(test, refusal.http_status, 400);
    CHECK_EQ_U64(test, refusal.channel, 5);
    CHECK_EQ_U64(test, refusal.text_bytes, 9);
    CHECK_EQ_MEM(test, instagram_audit_error_host.items[0].bytes + sizeof refusal,
                 refusal.text_bytes, "Bad image", 9);
    CHECK_EQ_U64(test, result->outcome, OUTCALL_OUTCOME_REFUSED);
    CHECK_EQ_U64(test, done.error_code, 100);
}

static void instagram_audit_error_refused_empty_message_omits_text(ctest_t *test) {
    outcall_go go_event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    outcall_answered answer = bench_make_answered(90, 400, INSTAGRAM_DRIVER_ANSWERED, 1);
    const outcall_result *result;
    instagram_audit_error_run(NULL, &go_event, &answer, "{\"error\":{\"code\":100,\"message\":\"\"}}");
    result = instagram_audit_error_result(test);
    CHECK_EQ_U64(test, result->outcome, OUTCALL_OUTCOME_REFUSED);
    CHECK_EQ_U64(test, instagram_audit_error_host.count, 1);
}

static void instagram_audit_error_unknown_and_malformed_bad_answer(ctest_t *test) {
    static const char *const bodies[7] = {
        "{\"error\":{\"code\":777}}",
        "{\"error\":{}}",
        "{\"error\":{\"code\":\"100\"}}",
        "{\"error\":{\"code\":100,\"code\":100}}",
        "not-json",
        "{}",
        "{\"error\":[]}"
    };
    outcall_go go_event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    outcall_answered answer = bench_make_answered(90, 400, INSTAGRAM_DRIVER_ANSWERED, 1);
    for (size_t index = 0; index < 7u; index++) {
        const outcall_result *result;
        channels_done_arg done;
        instagram_audit_error_run(NULL, &go_event, &answer, bodies[index]);
        result = instagram_audit_error_result(test);
        done = instagram_audit_error_done(result);
        CHECK_EQ_U64(test, result->outcome, OUTCALL_OUTCOME_BAD_ANSWER);
        CHECK_EQ_U64(test, result->exchanged, 1);
        CHECK_EQ_U64(test, done.flags, CHANNELS_DONE_FLAG_EXCHANGED);
        CHECK_EQ_U64(test, instagram_audit_error_host.count, 1);
    }
}

static void instagram_audit_error_http_fallback_statuses(ctest_t *test) {
    outcall_go go_event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    outcall_answered answer = bench_make_answered(90, 401, INSTAGRAM_DRIVER_ANSWERED, 1);
    const outcall_result *result;
    instagram_audit_error_run(NULL, &go_event, &answer, "{}");
    result = instagram_audit_error_result(test);
    CHECK_EQ_U64(test, result->outcome, OUTCALL_OUTCOME_UNAUTHORIZED);
    answer = bench_make_answered(90, 403, INSTAGRAM_DRIVER_ANSWERED, 1);
    instagram_audit_error_run(NULL, &go_event, &answer, "{}");
    result = instagram_audit_error_result(test);
    CHECK_EQ_U64(test, result->outcome, OUTCALL_OUTCOME_UNAUTHORIZED);
    answer = bench_make_answered(90, 400, INSTAGRAM_DRIVER_ANSWERED, 1);
    instagram_audit_error_run(NULL, &go_event, &answer, "{}");
    result = instagram_audit_error_result(test);
    CHECK_EQ_U64(test, result->outcome, OUTCALL_OUTCOME_BAD_ANSWER);
}

CTEST_SUITE("instagram_audit_answer_error",
            {"code_190_unauthorized", instagram_audit_error_code_190_unauthorized},
            {"rate_limit_codes", instagram_audit_error_rate_limit_codes},
            {"code_9_needs_day_subcode", instagram_audit_error_code_9_needs_day_subcode},
            {"http_429_limited", instagram_audit_error_http_429_limited},
            {"auth_permission_codes", instagram_audit_error_auth_permission_codes},
            {"not_ready_publish_step_limited",
             instagram_audit_error_not_ready_publish_step_limited},
            {"not_ready_on_send_step_bad_answer",
             instagram_audit_error_not_ready_on_send_step_bad_answer},
            {"temp_codes_unknown", instagram_audit_error_temp_codes_unknown},
            {"http_5xx_unknown", instagram_audit_error_http_5xx_unknown},
            {"content_refused_codes", instagram_audit_error_content_refused_codes},
            {"refused_message_emits_text", instagram_audit_error_refused_message_emits_text},
            {"refused_empty_message_omits_text", instagram_audit_error_refused_empty_message_omits_text},
            {"unknown_and_malformed_bad_answer",
             instagram_audit_error_unknown_and_malformed_bad_answer},
            {"http_fallback_statuses", instagram_audit_error_http_fallback_statuses})
