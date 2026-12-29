#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/chan_sends/tests/chan_sends_kit.h"
#include "systems/posting/channels/instagram/tests/instagram_bench.h"

static instagram_state instagram_audit_answer_state;
static instagram_state instagram_audit_answer_before;
static posting_content_state instagram_audit_answer_content;
static posting_content_view instagram_audit_answer_view;
static bench_host instagram_audit_answer_host;
static outcall_result instagram_audit_answer_result_slot;

static chan_sends_state instagram_audit_answer_sends;
static const uint8_t instagram_audit_answer_pub[CHANNELS_ID_BYTES] = {0xAAu};

static void instagram_audit_answer_run(const posting_content_state *content, const outcall_go *go_event,
                                       const outcall_answered *answer, const char *body_text) {
    ev_head go_head = bench_make_head(CHANNELS_OUTCALL_GO, 90, 1769889600);
    ev_head ans_head = bench_make_head(CHANNELS_OUTCALL_ANSWERED, 91, 1769889601);
    outcall_answered event = *answer;
    memset(&instagram_audit_answer_state, 0, sizeof instagram_audit_answer_state);
    memset(&instagram_audit_answer_sends, 0, sizeof instagram_audit_answer_sends);
    chan_sends_kit_from(&instagram_audit_answer_sends, instagram_audit_answer_pub, 1769889600);
    bench_host_fold(&instagram_2_module, &instagram_audit_answer_state, &go_head, go_event);
    memcpy(&instagram_audit_answer_before, &instagram_audit_answer_state,
           sizeof instagram_audit_answer_before);
    memset(&instagram_audit_answer_host, 0, sizeof instagram_audit_answer_host);
    memset(instagram_audit_answer_host.items, 0xA5, sizeof instagram_audit_answer_host.items);
    instagram_audit_answer_host.content = content;
    instagram_audit_answer_host.calls = &instagram_audit_answer_state.calls;
    instagram_audit_answer_host.sends = &instagram_audit_answer_sends;
    if (body_text != NULL) instagram_audit_answer_host.tail = core_str_from_cstr(body_text);
    event.body_bytes = posting_media_to_u32(instagram_audit_answer_host.tail.len);
    ans_head.len = sizeof event;
    (void)bench_host_run_handler(&instagram_audit_answer_host, &instagram_2_module, &ans_head, &event);
}

static const outcall_result *instagram_audit_answer_result(ctest_t *test) {
    size_t found = 0;
    size_t bad = 0;
    for (size_t index = 0; index < instagram_audit_answer_host.count; index++) {
        if (instagram_audit_answer_host.items[index].kind == CHANNELS_OUTCALL_RESULT) {
            memcpy(&instagram_audit_answer_result_slot, instagram_audit_answer_host.items[index].bytes,
                   sizeof instagram_audit_answer_result_slot);
            found += 1;
        }
    }
    for (size_t item_index = 0; item_index < 2u; item_index++) {
        size_t start = item_index < instagram_audit_answer_host.count
                           ? instagram_audit_answer_host.items[item_index].len
                           : 0;
        for (size_t pos = start; pos < sizeof instagram_audit_answer_host.items[0].bytes; pos++) {
            if (instagram_audit_answer_host.items[item_index].bytes[pos] != 0xA5u) bad++;
        }
    }
    CHECK_EQ_U64(test, found, 1);
    CHECK_EQ_U64(test, bad, 0);
    CHECK_EQ_MEM(test, &instagram_audit_answer_state, sizeof instagram_audit_answer_state,
                 &instagram_audit_answer_before, sizeof instagram_audit_answer_before);
    return &instagram_audit_answer_result_slot;
}

static channels_done_arg instagram_audit_answer_done(const outcall_result *result) {
    channels_done_arg done;
    memcpy(&done, result->done_arg, sizeof done);
    return done;
}

static void instagram_audit_answer_step_one_id_one_byte_ok(ctest_t *test) {
    outcall_go go_event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    outcall_answered answer = bench_make_answered(90, 200, INSTAGRAM_DRIVER_ANSWERED, 1);
    const outcall_result *result;
    channels_done_arg done;
    instagram_audit_answer_run(NULL, &go_event, &answer, "{\"id\":\"a\"}");
    result = instagram_audit_answer_result(test);
    done = instagram_audit_answer_done(result);
    CHECK_EQ_U64(test, result->outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, result->exchanged, 1);
    CHECK_EQ_U64(test, result->http_status, 200);
    CHECK_EQ_U64(test, done.flags, CHANNELS_DONE_FLAG_EXCHANGED);
    CHECK_EQ_U64(test, done.remote_id_bytes, 1);
    CHECK_EQ_MEM(test, done.remote_id, done.remote_id_bytes, "a", 1);
}

static void instagram_audit_answer_step_one_id_31_bytes_ok(ctest_t *test) {
    outcall_go go_event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    outcall_answered answer = bench_make_answered(90, 200, INSTAGRAM_DRIVER_ANSWERED, 1);
    const outcall_result *result;
    channels_done_arg done;
    instagram_audit_answer_run(NULL, &go_event, &answer,
        "{\"id\":\"1234567890123456789012345678901\"}");
    result = instagram_audit_answer_result(test);
    done = instagram_audit_answer_done(result);
    CHECK_EQ_U64(test, result->outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, done.flags, CHANNELS_DONE_FLAG_EXCHANGED);
    CHECK_EQ_U64(test, done.remote_id_bytes, 31);
    CHECK_EQ_MEM(test, done.remote_id, done.remote_id_bytes,
                 "1234567890123456789012345678901", 31);
}

static void instagram_audit_answer_step_one_id_32_bytes_bad_answer(ctest_t *test) {
    outcall_go go_event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    outcall_answered answer = bench_make_answered(90, 200, INSTAGRAM_DRIVER_ANSWERED, 1);
    const outcall_result *result;
    channels_done_arg done;
    instagram_audit_answer_run(NULL, &go_event, &answer,
        "{\"id\":\"12345678901234567890123456789012\"}");
    result = instagram_audit_answer_result(test);
    done = instagram_audit_answer_done(result);
    CHECK_EQ_U64(test, result->outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, result->exchanged, 1);
    CHECK_EQ_U64(test, done.flags, CHANNELS_DONE_FLAG_EXCHANGED);
    CHECK_EQ_U64(test, done.remote_id_bytes, 0);
}

static void instagram_audit_answer_step_two_id_one_byte_ok(ctest_t *test) {
    outcall_go go_event = bench_make_go(CHANNELS_OP_PUBLISH_STEP, CHANNELS_STEP_PUBLISH, "ctr_1");
    outcall_answered answer = bench_make_answered(90, 200, INSTAGRAM_DRIVER_ANSWERED, 1);
    const outcall_result *result;
    channels_done_arg done;
    instagram_audit_answer_run(NULL, &go_event, &answer, "{\"id\":\"a\"}");
    result = instagram_audit_answer_result(test);
    done = instagram_audit_answer_done(result);
    CHECK_EQ_U64(test, result->outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, done.flags, CHANNELS_DONE_FLAG_EXCHANGED);
    CHECK_EQ_U64(test, done.remote_id_bytes, 1);
    CHECK_EQ_MEM(test, done.remote_id, done.remote_id_bytes, "a", 1);
}

static void instagram_audit_answer_step_two_id_36_bytes_ok(ctest_t *test) {
    outcall_go go_event = bench_make_go(CHANNELS_OP_PUBLISH_STEP, CHANNELS_STEP_PUBLISH, "ctr_1");
    outcall_answered answer = bench_make_answered(90, 200, INSTAGRAM_DRIVER_ANSWERED, 1);
    const outcall_result *result;
    channels_done_arg done;
    instagram_audit_answer_run(NULL, &go_event, &answer,
        "{\"id\":\"012345678901234567890123456789012345\"}");
    result = instagram_audit_answer_result(test);
    done = instagram_audit_answer_done(result);
    CHECK_EQ_U64(test, result->outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, done.flags, CHANNELS_DONE_FLAG_EXCHANGED);
    CHECK_EQ_U64(test, done.remote_id_bytes, 36);
    CHECK_EQ_MEM(test, done.remote_id, done.remote_id_bytes,
                 "012345678901234567890123456789012345", 36);
}

static void instagram_audit_answer_step_two_id_37_bytes_bad_answer(ctest_t *test) {
    outcall_go go_event = bench_make_go(CHANNELS_OP_PUBLISH_STEP, CHANNELS_STEP_PUBLISH, "ctr_1");
    outcall_answered answer = bench_make_answered(90, 200, INSTAGRAM_DRIVER_ANSWERED, 1);
    const outcall_result *result;
    channels_done_arg done;
    instagram_audit_answer_run(NULL, &go_event, &answer,
        "{\"id\":\"0123456789012345678901234567890123456\"}");
    result = instagram_audit_answer_result(test);
    done = instagram_audit_answer_done(result);
    CHECK_EQ_U64(test, result->outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, result->exchanged, 1);
    CHECK_EQ_U64(test, done.flags, CHANNELS_DONE_FLAG_EXCHANGED);
    CHECK_EQ_U64(test, done.remote_id_bytes, 0);
}

static void instagram_audit_answer_container_finished_present(ctest_t *test) {
    outcall_go go_event = bench_make_go(CHANNELS_OP_CHECK, CHANNELS_STEP_CONTAINER, "ctr_1");
    outcall_answered answer = bench_make_answered(90, 200, INSTAGRAM_DRIVER_ANSWERED, 1);
    const outcall_result *result;
    channels_done_arg done;
    instagram_audit_answer_run(NULL, &go_event, &answer,
        "{\"status_code\":\"FINISHED\",\"id\":\"ctr_1\"}");
    result = instagram_audit_answer_result(test);
    done = instagram_audit_answer_done(result);
    CHECK_EQ_U64(test, result->outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, done.check_verdict, CHANNELS_CHECK_PRESENT);
    CHECK_EQ_U64(test, done.error_code, 2);
    CHECK_EQ_U64(test, done.remote_id_bytes, 5);
    CHECK_EQ_MEM(test, done.remote_id, done.remote_id_bytes, "ctr_1", 5);
}

static void instagram_audit_answer_container_published_present(ctest_t *test) {
    outcall_go go_event = bench_make_go(CHANNELS_OP_CHECK, CHANNELS_STEP_CONTAINER, "ctr_1");
    outcall_answered answer = bench_make_answered(90, 200, INSTAGRAM_DRIVER_ANSWERED, 1);
    const outcall_result *result;
    channels_done_arg done;
    instagram_audit_answer_run(NULL, &go_event, &answer,
        "{\"status_code\":\"PUBLISHED\",\"id\":\"med_55\"}");
    result = instagram_audit_answer_result(test);
    done = instagram_audit_answer_done(result);
    CHECK_EQ_U64(test, result->outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, done.check_verdict, CHANNELS_CHECK_PRESENT);
    CHECK_EQ_U64(test, done.error_code, 5);
    CHECK_EQ_U64(test, done.remote_id_bytes, 6);
    CHECK_EQ_MEM(test, done.remote_id, done.remote_id_bytes, "med_55", 6);
}

static void instagram_audit_answer_container_published_id_37_bad_answer(ctest_t *test) {
    outcall_go go_event = bench_make_go(CHANNELS_OP_CHECK, CHANNELS_STEP_CONTAINER, "ctr_1");
    outcall_answered answer = bench_make_answered(90, 200, INSTAGRAM_DRIVER_ANSWERED, 1);
    const outcall_result *result;
    instagram_audit_answer_run(NULL, &go_event, &answer,
        "{\"status_code\":\"PUBLISHED\",\"id\":\"0123456789012345678901234567890123456\"}");
    result = instagram_audit_answer_result(test);
    CHECK_EQ_U64(test, result->outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, result->exchanged, 1);
}

static void instagram_audit_answer_container_in_progress_unsure(ctest_t *test) {
    outcall_go go_event = bench_make_go(CHANNELS_OP_CHECK, CHANNELS_STEP_CONTAINER, "ctr_1");
    outcall_answered answer = bench_make_answered(90, 200, INSTAGRAM_DRIVER_ANSWERED, 1);
    const outcall_result *result;
    channels_done_arg done;
    instagram_audit_answer_run(NULL, &go_event, &answer,
        "{\"status_code\":\"IN_PROGRESS\",\"id\":\"ctr_1\"}");
    result = instagram_audit_answer_result(test);
    done = instagram_audit_answer_done(result);
    CHECK_EQ_U64(test, result->outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, done.check_verdict, CHANNELS_CHECK_UNSURE);
    CHECK_EQ_U64(test, done.error_code, 1);
    CHECK_EQ_U64(test, done.remote_id_bytes, 0);
}

static void instagram_audit_answer_container_error_absent(ctest_t *test) {
    outcall_go go_event = bench_make_go(CHANNELS_OP_CHECK, CHANNELS_STEP_CONTAINER, "ctr_1");
    outcall_answered answer = bench_make_answered(90, 200, INSTAGRAM_DRIVER_ANSWERED, 1);
    const outcall_result *result;
    channels_done_arg done;
    instagram_audit_answer_run(NULL, &go_event, &answer,
        "{\"status_code\":\"ERROR\",\"id\":\"ctr_1\"}");
    result = instagram_audit_answer_result(test);
    done = instagram_audit_answer_done(result);
    CHECK_EQ_U64(test, result->outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, done.check_verdict, CHANNELS_CHECK_ABSENT);
    CHECK_EQ_U64(test, done.error_code, 3);
    CHECK_EQ_U64(test, done.remote_id_bytes, 0);
}

static void instagram_audit_answer_container_expired_absent(ctest_t *test) {
    outcall_go go_event = bench_make_go(CHANNELS_OP_CHECK, CHANNELS_STEP_CONTAINER, "ctr_1");
    outcall_answered answer = bench_make_answered(90, 200, INSTAGRAM_DRIVER_ANSWERED, 1);
    const outcall_result *result;
    channels_done_arg done;
    instagram_audit_answer_run(NULL, &go_event, &answer,
        "{\"status_code\":\"EXPIRED\",\"id\":\"ctr_1\"}");
    result = instagram_audit_answer_result(test);
    done = instagram_audit_answer_done(result);
    CHECK_EQ_U64(test, result->outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, done.check_verdict, CHANNELS_CHECK_ABSENT);
    CHECK_EQ_U64(test, done.error_code, 4);
    CHECK_EQ_U64(test, done.remote_id_bytes, 0);
}

static void instagram_audit_answer_container_unknown_status_bad_answer(ctest_t *test) {
    outcall_go go_event = bench_make_go(CHANNELS_OP_CHECK, CHANNELS_STEP_CONTAINER, "ctr_1");
    outcall_answered answer = bench_make_answered(90, 200, INSTAGRAM_DRIVER_ANSWERED, 1);
    const outcall_result *result;
    channels_done_arg done;
    instagram_audit_answer_run(NULL, &go_event, &answer,
        "{\"status_code\":\"WEIRD\",\"id\":\"ctr_1\"}");
    result = instagram_audit_answer_result(test);
    done = instagram_audit_answer_done(result);
    CHECK_EQ_U64(test, result->outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, result->exchanged, 1);
    CHECK_EQ_U64(test, done.flags, CHANNELS_DONE_FLAG_EXCHANGED);
    CHECK_EQ_U64(test, done.check_verdict, 0);
    CHECK_EQ_U64(test, done.remote_id_bytes, 0);
}

static void instagram_audit_answer_quota_data_array_shape(ctest_t *test) {
    outcall_go go_event = bench_make_go(CHANNELS_OP_CHECK, CHANNELS_STEP_SINGLE, "quota");
    outcall_answered answer = bench_make_answered(90, 200, INSTAGRAM_DRIVER_ANSWERED, 1);
    const outcall_result *result;
    channels_done_arg done;
    instagram_audit_answer_run(NULL, &go_event, &answer,
        "{\"data\":[{\"quota_usage\":7,\"config\":{\"quota_total\":100}}]}");
    result = instagram_audit_answer_result(test);
    done = instagram_audit_answer_done(result);
    CHECK_EQ_U64(test, result->outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, result->exchanged, 1);
    CHECK_EQ_U64(test, done.flags, CHANNELS_DONE_FLAG_EXCHANGED);
    CHECK_EQ_U64(test, done.error_code, 7);
    CHECK_EQ_U64(test, done.expires_in_s, 100);
    CHECK_EQ_U64(test, done.remote_id_bytes, 0);
    CHECK_EQ_U64(test, done.check_verdict, 0);
}

static void instagram_audit_answer_quota_root_shape(ctest_t *test) {
    outcall_go go_event = bench_make_go(CHANNELS_OP_CHECK, CHANNELS_STEP_SINGLE, "quota");
    outcall_answered answer = bench_make_answered(90, 200, INSTAGRAM_DRIVER_ANSWERED, 1);
    const outcall_result *result;
    channels_done_arg done;
    instagram_audit_answer_run(NULL, &go_event, &answer,
        "{\"quota_usage\":5,\"config\":{\"quota_total\":50}}");
    result = instagram_audit_answer_result(test);
    done = instagram_audit_answer_done(result);
    CHECK_EQ_U64(test, result->outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, done.error_code, 5);
    CHECK_EQ_U64(test, done.expires_in_s, 50);
    CHECK_EQ_U64(test, done.remote_id_bytes, 0);
}

static void instagram_audit_answer_quota_malformed_bad_answer(ctest_t *test) {
    static const char *const bodies[3] = {
        "{\"data\":[{\"quota_usage\":7}]}",
        "{\"data\":[]}",
        "not-json"
    };
    outcall_go go_event = bench_make_go(CHANNELS_OP_CHECK, CHANNELS_STEP_SINGLE, "quota");
    outcall_answered answer = bench_make_answered(90, 200, INSTAGRAM_DRIVER_ANSWERED, 1);
    for (size_t index = 0; index < 3u; index++) {
        const outcall_result *result;
        channels_done_arg done;
        instagram_audit_answer_run(NULL, &go_event, &answer, bodies[index]);
        result = instagram_audit_answer_result(test);
        done = instagram_audit_answer_done(result);
        CHECK_EQ_U64(test, result->outcome, OUTCALL_OUTCOME_BAD_ANSWER);
        CHECK_EQ_U64(test, result->exchanged, 1);
        CHECK_EQ_U64(test, done.flags, CHANNELS_DONE_FLAG_EXCHANGED);
        CHECK_EQ_U64(test, done.error_code, 0);
        CHECK_EQ_U64(test, done.expires_in_s, 0);
        CHECK_EQ_U64(test, done.remote_id_bytes, 0);
    }
}

static void instagram_audit_answer_list_clean_miss_absent(ctest_t *test) {
    outcall_go go_event = bench_make_go(CHANNELS_OP_CHECK, CHANNELS_STEP_PUBLISH, NULL);
    outcall_answered answer = bench_make_answered(90, 200, INSTAGRAM_DRIVER_ANSWERED, 1);
    const outcall_result *result;
    channels_done_arg done;
    bench_init_view(&instagram_audit_answer_view, bench_fake_image_url, "Concert tonight");
    bench_load_pc(&instagram_audit_answer_content, &instagram_audit_answer_view);
    instagram_audit_answer_run(&instagram_audit_answer_content, &go_event, &answer,
        "{\"data\":[{\"id\":\"med_2\",\"caption\":\"Different post\","
        "\"timestamp\":\"2026-01-31T20:05:00+0000\"}]}");
    result = instagram_audit_answer_result(test);
    done = instagram_audit_answer_done(result);
    CHECK_EQ_U64(test, result->outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, done.check_verdict, CHANNELS_CHECK_ABSENT);
    CHECK_EQ_U64(test, instagram_audit_answer_host.count, 1);
}

static void instagram_audit_answer_list_no_approved_target_unsure(ctest_t *test) {
    outcall_go go_event = bench_make_go(CHANNELS_OP_CHECK, CHANNELS_STEP_PUBLISH, NULL);
    outcall_answered answer = bench_make_answered(90, 200, INSTAGRAM_DRIVER_ANSWERED, 1);
    const outcall_result *result;
    channels_done_arg done;
    bench_init_view(&instagram_audit_answer_view, bench_fake_image_url, "Concert tonight");
    instagram_audit_answer_view.approved = 0;
    bench_load_pc(&instagram_audit_answer_content, &instagram_audit_answer_view);
    instagram_audit_answer_run(&instagram_audit_answer_content, &go_event, &answer, "{\"data\":[]}");
    result = instagram_audit_answer_result(test);
    done = instagram_audit_answer_done(result);
    CHECK_EQ_U64(test, result->outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, done.check_verdict, CHANNELS_CHECK_UNSURE);
    CHECK_EQ_U64(test, instagram_audit_answer_host.count, 1);
}

static void instagram_audit_answer_list_missing_content_unsure(ctest_t *test) {
    outcall_go go_event = bench_make_go(CHANNELS_OP_CHECK, CHANNELS_STEP_PUBLISH, NULL);
    outcall_answered answer = bench_make_answered(90, 200, INSTAGRAM_DRIVER_ANSWERED, 1);
    const outcall_result *result;
    channels_done_arg done;
    instagram_audit_answer_run(NULL, &go_event, &answer, "{\"data\":[]}");
    result = instagram_audit_answer_result(test);
    done = instagram_audit_answer_done(result);
    CHECK_EQ_U64(test, result->outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, done.check_verdict, CHANNELS_CHECK_UNSURE);
    CHECK_EQ_U64(test, instagram_audit_answer_host.count, 1);
}

static void instagram_audit_answer_list_missing_caption_unsure(ctest_t *test) {
    outcall_go go_event = bench_make_go(CHANNELS_OP_CHECK, CHANNELS_STEP_PUBLISH, NULL);
    outcall_answered answer = bench_make_answered(90, 200, INSTAGRAM_DRIVER_ANSWERED, 1);
    const outcall_result *result;
    channels_done_arg done;
    bench_init_view(&instagram_audit_answer_view, bench_fake_image_url, "Concert tonight");
    bench_load_pc(&instagram_audit_answer_content, &instagram_audit_answer_view);
    instagram_audit_answer_run(&instagram_audit_answer_content, &go_event, &answer,
        "{\"data\":[{\"id\":\"med_2\",\"timestamp\":\"2026-01-31T20:05:00+0000\"}]}");
    result = instagram_audit_answer_result(test);
    done = instagram_audit_answer_done(result);
    CHECK_EQ_U64(test, result->outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, done.check_verdict, CHANNELS_CHECK_UNSURE);
}

static void instagram_audit_answer_list_missing_id_unsure(ctest_t *test) {
    outcall_go go_event = bench_make_go(CHANNELS_OP_CHECK, CHANNELS_STEP_PUBLISH, NULL);
    outcall_answered answer = bench_make_answered(90, 200, INSTAGRAM_DRIVER_ANSWERED, 1);
    const outcall_result *result;
    channels_done_arg done;
    bench_init_view(&instagram_audit_answer_view, bench_fake_image_url, "Concert tonight");
    bench_load_pc(&instagram_audit_answer_content, &instagram_audit_answer_view);
    instagram_audit_answer_run(&instagram_audit_answer_content, &go_event, &answer,
        "{\"data\":[{\"caption\":\"Concert tonight\",\"timestamp\":\"2026-01-31T20:05:00+0000\"}]}");
    result = instagram_audit_answer_result(test);
    done = instagram_audit_answer_done(result);
    CHECK_EQ_U64(test, result->outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, done.check_verdict, CHANNELS_CHECK_UNSURE);
}

static void instagram_audit_answer_list_bad_timestamp_unsure(ctest_t *test) {
    outcall_go go_event = bench_make_go(CHANNELS_OP_CHECK, CHANNELS_STEP_PUBLISH, NULL);
    outcall_answered answer = bench_make_answered(90, 200, INSTAGRAM_DRIVER_ANSWERED, 1);
    const outcall_result *result;
    channels_done_arg done;
    bench_init_view(&instagram_audit_answer_view, bench_fake_image_url, "Concert tonight");
    bench_load_pc(&instagram_audit_answer_content, &instagram_audit_answer_view);
    instagram_audit_answer_run(&instagram_audit_answer_content, &go_event, &answer,
        "{\"data\":[{\"id\":\"med_2\",\"caption\":\"Concert tonight\",\"timestamp\":\"bad\"}]}");
    result = instagram_audit_answer_result(test);
    done = instagram_audit_answer_done(result);
    CHECK_EQ_U64(test, result->outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, done.check_verdict, CHANNELS_CHECK_UNSURE);
}

static void instagram_audit_answer_list_invalid_envelope_bad_answer(ctest_t *test) {
    outcall_go go_event = bench_make_go(CHANNELS_OP_CHECK, CHANNELS_STEP_PUBLISH, NULL);
    outcall_answered answer = bench_make_answered(90, 200, INSTAGRAM_DRIVER_ANSWERED, 1);
    const outcall_result *result;
    bench_init_view(&instagram_audit_answer_view, bench_fake_image_url, "Concert tonight");
    bench_load_pc(&instagram_audit_answer_content, &instagram_audit_answer_view);
    instagram_audit_answer_run(&instagram_audit_answer_content, &go_event, &answer, "{\"wrong\":[]}");
    result = instagram_audit_answer_result(test);
    CHECK_EQ_U64(test, result->outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, result->exchanged, 1);
    CHECK_EQ_U64(test, instagram_audit_answer_host.count, 1);
}

static void instagram_audit_answer_list_match_without_permalink(ctest_t *test) {
    outcall_go go_event = bench_make_go(CHANNELS_OP_CHECK, CHANNELS_STEP_PUBLISH, NULL);
    outcall_answered answer = bench_make_answered(90, 200, INSTAGRAM_DRIVER_ANSWERED, 1);
    const outcall_result *result;
    channels_done_arg done;
    bench_init_view(&instagram_audit_answer_view, bench_fake_image_url, "Concert tonight");
    bench_load_pc(&instagram_audit_answer_content, &instagram_audit_answer_view);
    instagram_audit_answer_run(&instagram_audit_answer_content, &go_event, &answer,
        "{\"data\":[{\"id\":\"med_2\",\"caption\":\"Concert tonight\","
        "\"timestamp\":\"2026-01-31T20:05:00+0000\"}]}");
    result = instagram_audit_answer_result(test);
    done = instagram_audit_answer_done(result);
    CHECK_EQ_U64(test, result->outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, done.check_verdict, CHANNELS_CHECK_PRESENT);
    CHECK_EQ_U64(test, done.remote_id_bytes, 5);
    CHECK_EQ_U64(test, instagram_audit_answer_host.count, 1);
}

static void instagram_audit_answer_list_credential_permalink_dropped(ctest_t *test) {
    outcall_go go_event = bench_make_go(CHANNELS_OP_CHECK, CHANNELS_STEP_PUBLISH, NULL);
    outcall_answered answer = bench_make_answered(90, 200, INSTAGRAM_DRIVER_ANSWERED, 1);
    const outcall_result *result;
    channels_done_arg done;
    bench_init_view(&instagram_audit_answer_view, bench_fake_image_url, "Concert tonight");
    bench_load_pc(&instagram_audit_answer_content, &instagram_audit_answer_view);
    instagram_audit_answer_run(&instagram_audit_answer_content, &go_event, &answer,
        "{\"data\":[{\"id\":\"med_2\",\"caption\":\"Concert tonight\","
        "\"timestamp\":\"2026-01-31T20:05:00+0000\","
        "\"permalink\":\"https://user:pass@example.invalid/p/2\"}]}");
    result = instagram_audit_answer_result(test);
    done = instagram_audit_answer_done(result);
    CHECK_EQ_U64(test, result->outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, done.check_verdict, CHANNELS_CHECK_PRESENT);
    CHECK_EQ_U64(test, instagram_audit_answer_host.count, 1);
}

CTEST_SUITE("instagram_audit_answer",
            {"step_one_id_one_byte_ok", instagram_audit_answer_step_one_id_one_byte_ok},
            {"step_one_id_31_bytes_ok", instagram_audit_answer_step_one_id_31_bytes_ok},
            {"step_one_id_32_bytes_bad_answer", instagram_audit_answer_step_one_id_32_bytes_bad_answer},
            {"step_two_id_one_byte_ok", instagram_audit_answer_step_two_id_one_byte_ok},
            {"step_two_id_36_bytes_ok", instagram_audit_answer_step_two_id_36_bytes_ok},
            {"step_two_id_37_bytes_bad_answer", instagram_audit_answer_step_two_id_37_bytes_bad_answer},
            {"container_finished_present", instagram_audit_answer_container_finished_present},
            {"container_published_present", instagram_audit_answer_container_published_present},
            {"container_published_id_37_bad_answer",
             instagram_audit_answer_container_published_id_37_bad_answer},
            {"container_in_progress_unsure", instagram_audit_answer_container_in_progress_unsure},
            {"container_error_absent", instagram_audit_answer_container_error_absent},
            {"container_expired_absent", instagram_audit_answer_container_expired_absent},
            {"container_unknown_status_bad_answer",
             instagram_audit_answer_container_unknown_status_bad_answer},
            {"quota_data_array_shape", instagram_audit_answer_quota_data_array_shape},
            {"quota_root_shape", instagram_audit_answer_quota_root_shape},
            {"quota_malformed_bad_answer", instagram_audit_answer_quota_malformed_bad_answer},
            {"list_clean_miss_absent", instagram_audit_answer_list_clean_miss_absent},
            {"list_no_approved_target_unsure", instagram_audit_answer_list_no_approved_target_unsure},
            {"list_missing_content_unsure", instagram_audit_answer_list_missing_content_unsure},
            {"list_missing_caption_unsure", instagram_audit_answer_list_missing_caption_unsure},
            {"list_missing_id_unsure", instagram_audit_answer_list_missing_id_unsure},
            {"list_bad_timestamp_unsure", instagram_audit_answer_list_bad_timestamp_unsure},
            {"list_invalid_envelope_bad_answer", instagram_audit_answer_list_invalid_envelope_bad_answer},
            {"list_match_without_permalink", instagram_audit_answer_list_match_without_permalink},
            {"list_credential_permalink_dropped", instagram_audit_answer_list_credential_permalink_dropped})
