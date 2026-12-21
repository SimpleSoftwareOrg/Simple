#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/instagram_answer/instagram_answer.h"

typedef struct instagram_refusal_outcome_box {
    uint64_t lead;
    instagram_parse_outcome value;
    unsigned char tail[16];
} instagram_refusal_outcome_box;

static instagram_parse_scratch instagram_refusal_scratch_slot;
static instagram_refusal_outcome_box instagram_refusal_outcome_slot;
static instagram_call_record instagram_refusal_record_slot;
static outcall_answered instagram_refusal_event_slot;
static instagram_parse_input instagram_refusal_input_slot;
static instagram_check_target instagram_refusal_target_slot;
static const unsigned char instagram_refusal_answer_tail[16] = "guard-tail-0004";

static void instagram_refusal_answer_begin(void) {
    memset(&instagram_refusal_outcome_slot, 0, sizeof instagram_refusal_outcome_slot);
    instagram_refusal_outcome_slot.lead = 0xF0F0F0F012121212ULL;
    memcpy(instagram_refusal_outcome_slot.tail, instagram_refusal_answer_tail,
           sizeof instagram_refusal_outcome_slot.tail);
}

static void instagram_refusal_answer_guard(ctest_t *test) {
    CHECK_EQ_U64(test, instagram_refusal_outcome_slot.lead, 0xF0F0F0F012121212ULL);
    CHECK_EQ_MEM(test, instagram_refusal_outcome_slot.tail, sizeof instagram_refusal_outcome_slot.tail,
                 instagram_refusal_answer_tail, 16);
}

static void instagram_refusal_expect(ctest_t *test, uint8_t outcome) {
    CHECK_EQ_U64(test, instagram_refusal_outcome_slot.value.result.outcome, outcome);
    instagram_refusal_answer_guard(test);
}

static void instagram_refusal_record_set(uint16_t operation, uint8_t step, const char *ref) {
    size_t length = ref != NULL ? strlen(ref) : 0;
    memset(&instagram_refusal_record_slot, 0, sizeof instagram_refusal_record_slot);
    instagram_refusal_record_slot.go_seq = 9;
    instagram_refusal_record_slot.operation = operation;
    instagram_refusal_record_slot.step = step;
    if (length > 0 && length <= INSTAGRAM_CONTAINER_ID_MAX) {
        memcpy(instagram_refusal_record_slot.ref, ref, length);
        instagram_refusal_record_slot.ref_bytes = posting_media_to_u8(length);
    }
}

static void instagram_refusal_event_set(uint16_t status, uint8_t outcome, uint8_t exchanged) {
    memset(&instagram_refusal_event_slot, 0, sizeof instagram_refusal_event_slot);
    instagram_refusal_event_slot.go_seq = 9;
    instagram_refusal_event_slot.status = status;
    instagram_refusal_event_slot.outcome = outcome;
    instagram_refusal_event_slot.exchanged = exchanged;
}

static void instagram_refusal_target_ready(void) {
    memset(&instagram_refusal_target_slot, 0, sizeof instagram_refusal_target_slot);
    instagram_refusal_target_slot.has_target = 1;
    instagram_refusal_target_slot.start_utc = 1769889600;
    instagram_refusal_target_slot.prefix_bytes = 6;
    memcpy(instagram_refusal_target_slot.prefix, "Wanted", 6);
}

static void instagram_refusal_run(const char *text, const instagram_check_target *target) {
    memset(&instagram_refusal_input_slot, 0, sizeof instagram_refusal_input_slot);
    instagram_refusal_input_slot.record = &instagram_refusal_record_slot;
    instagram_refusal_input_slot.event = &instagram_refusal_event_slot;
    instagram_refusal_input_slot.scratch = &instagram_refusal_scratch_slot;
    instagram_refusal_input_slot.target = target;
    instagram_refusal_input_slot.body = text != NULL ? core_str_from_cstr(text) : (core_str_t){NULL, 0};
    instagram_refusal_answer_begin();
    instagram_parse_answer(&instagram_refusal_input_slot, &instagram_refusal_outcome_slot.value);
}

static channels_done_arg instagram_refusal_done(void) {
    channels_done_arg done;
    memcpy(&done, instagram_refusal_outcome_slot.value.result.done_arg, sizeof done);
    return done;
}

static void t_refuse_null_record_untouched(ctest_t *test) {
    instagram_refusal_record_set(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    instagram_refusal_event_set(200, INSTAGRAM_DRIVER_ANSWERED, 1);
    memset(&instagram_refusal_input_slot, 0, sizeof instagram_refusal_input_slot);
    instagram_refusal_input_slot.event = &instagram_refusal_event_slot;
    instagram_refusal_input_slot.scratch = &instagram_refusal_scratch_slot;
    instagram_refusal_input_slot.body = core_str_from_cstr("{\"id\":\"ctr_1\"}");
    instagram_refusal_answer_begin();
    instagram_refusal_outcome_slot.value.error_subcode = 77;
    instagram_parse_answer(&instagram_refusal_input_slot, &instagram_refusal_outcome_slot.value);
    CHECK_EQ_U64(test, instagram_refusal_outcome_slot.value.error_subcode, 77);
    instagram_refusal_answer_guard(test);
}

static void t_refuse_null_event_untouched(ctest_t *test) {
    instagram_refusal_record_set(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    memset(&instagram_refusal_input_slot, 0, sizeof instagram_refusal_input_slot);
    instagram_refusal_input_slot.record = &instagram_refusal_record_slot;
    instagram_refusal_input_slot.scratch = &instagram_refusal_scratch_slot;
    instagram_refusal_input_slot.body = core_str_from_cstr("{\"id\":\"ctr_1\"}");
    instagram_refusal_answer_begin();
    instagram_refusal_outcome_slot.value.error_subcode = 77;
    instagram_parse_answer(&instagram_refusal_input_slot, &instagram_refusal_outcome_slot.value);
    CHECK_EQ_U64(test, instagram_refusal_outcome_slot.value.error_subcode, 77);
    instagram_refusal_answer_guard(test);
}

static void t_refuse_null_outcome_ignored(ctest_t *test) {
    instagram_refusal_record_set(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    instagram_refusal_event_set(200, INSTAGRAM_DRIVER_ANSWERED, 1);
    memset(&instagram_refusal_input_slot, 0, sizeof instagram_refusal_input_slot);
    instagram_refusal_input_slot.record = &instagram_refusal_record_slot;
    instagram_refusal_input_slot.event = &instagram_refusal_event_slot;
    instagram_refusal_input_slot.scratch = &instagram_refusal_scratch_slot;
    instagram_refusal_input_slot.body = core_str_from_cstr("{\"id\":\"ctr_1\"}");
    instagram_refusal_answer_begin();
    instagram_parse_answer(&instagram_refusal_input_slot, NULL);
    instagram_refusal_answer_guard(test);
}

static void t_refuse_driver_tls_unreachable(ctest_t *test) {
    instagram_refusal_record_set(CHANNELS_OP_PUBLISH_STEP, CHANNELS_STEP_PUBLISH, "ctr_1");
    instagram_refusal_event_set(0, INSTAGRAM_DRIVER_TLS, 0);
    instagram_refusal_run(NULL, NULL);
    instagram_refusal_expect(test, OUTCALL_OUTCOME_UNREACHABLE);
    CHECK_EQ_U64(test, instagram_refusal_done().flags, CHANNELS_DONE_FLAG_NOT_SENT);
}

static void t_refuse_driver_tls_exchanged_unknown(ctest_t *test) {
    instagram_refusal_record_set(CHANNELS_OP_PUBLISH_STEP, CHANNELS_STEP_PUBLISH, "ctr_1");
    instagram_refusal_event_set(200, INSTAGRAM_DRIVER_TLS, 1);
    instagram_refusal_run(NULL, NULL);
    instagram_refusal_expect(test, OUTCALL_OUTCOME_UNKNOWN);
    CHECK_EQ_U64(test, instagram_refusal_outcome_slot.value.result.exchanged, 1);
    CHECK_EQ_U64(test, instagram_refusal_done().flags, CHANNELS_DONE_FLAG_EXCHANGED);
}

static void t_refuse_driver_timeout(ctest_t *test) {
    instagram_refusal_record_set(CHANNELS_OP_PUBLISH_STEP, CHANNELS_STEP_PUBLISH, "ctr_1");
    instagram_refusal_event_set(0, INSTAGRAM_DRIVER_TIMEOUT, 0);
    instagram_refusal_run(NULL, NULL);
    instagram_refusal_expect(test, OUTCALL_OUTCOME_TIMEOUT);
}

static void t_refuse_driver_too_large_send(ctest_t *test) {
    instagram_refusal_record_set(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    instagram_refusal_event_set(200, INSTAGRAM_DRIVER_TOO_LARGE, 1);
    instagram_refusal_run(NULL, NULL);
    instagram_refusal_expect(test, OUTCALL_OUTCOME_TOO_LARGE);
}

static void t_refuse_driver_too_large_publish_not_exchanged(ctest_t *test) {
    instagram_refusal_record_set(CHANNELS_OP_PUBLISH_STEP, CHANNELS_STEP_PUBLISH, "ctr_1");
    instagram_refusal_event_set(0, INSTAGRAM_DRIVER_TOO_LARGE, 0);
    instagram_refusal_run(NULL, NULL);
    instagram_refusal_expect(test, OUTCALL_OUTCOME_TOO_LARGE);
}

static void t_refuse_driver_bad_answer(ctest_t *test) {
    instagram_refusal_record_set(CHANNELS_OP_PUBLISH_STEP, CHANNELS_STEP_PUBLISH, "ctr_1");
    instagram_refusal_event_set(0, INSTAGRAM_DRIVER_BAD_ANSWER, 0);
    instagram_refusal_run(NULL, NULL);
    instagram_refusal_expect(test, OUTCALL_OUTCOME_BAD_ANSWER);
}

static void t_refuse_driver_busy(ctest_t *test) {
    instagram_refusal_record_set(CHANNELS_OP_PUBLISH_STEP, CHANNELS_STEP_PUBLISH, "ctr_1");
    instagram_refusal_event_set(0, INSTAGRAM_DRIVER_BUSY, 0);
    instagram_refusal_run(NULL, NULL);
    instagram_refusal_expect(test, OUTCALL_OUTCOME_LIMITED);
}

static void t_refuse_driver_no_room(ctest_t *test) {
    instagram_refusal_record_set(CHANNELS_OP_PUBLISH_STEP, CHANNELS_STEP_PUBLISH, "ctr_1");
    instagram_refusal_event_set(0, INSTAGRAM_DRIVER_NO_ROOM, 0);
    instagram_refusal_run(NULL, NULL);
    instagram_refusal_expect(test, OUTCALL_OUTCOME_TOO_LARGE);
}

static void t_refuse_driver_unknown_code(ctest_t *test) {
    instagram_refusal_record_set(CHANNELS_OP_PUBLISH_STEP, CHANNELS_STEP_PUBLISH, "ctr_1");
    instagram_refusal_event_set(0, 10, 0);
    instagram_refusal_run(NULL, NULL);
    instagram_refusal_expect(test, OUTCALL_OUTCOME_UNKNOWN);
    CHECK_EQ_U64(test, instagram_refusal_outcome_slot.value.result.exchanged, 1);
    CHECK_EQ_U64(test, instagram_refusal_done().flags, CHANNELS_DONE_FLAG_EXCHANGED);
}

static void t_refuse_driver_no_secret_resets_exchanged(ctest_t *test) {
    instagram_refusal_record_set(CHANNELS_OP_PUBLISH_STEP, CHANNELS_STEP_PUBLISH, "ctr_1");
    instagram_refusal_event_set(200, INSTAGRAM_DRIVER_NO_SECRET, 1);
    instagram_refusal_run(NULL, NULL);
    instagram_refusal_expect(test, OUTCALL_OUTCOME_NOT_CONFIGURED);
    CHECK_EQ_U64(test, instagram_refusal_outcome_slot.value.result.exchanged, 0);
    CHECK_EQ_U64(test, instagram_refusal_done().flags, CHANNELS_DONE_FLAG_NOT_SENT);
}

static void t_answer_driver_error_without_scratch(ctest_t *test) {
    instagram_refusal_record_set(CHANNELS_OP_PUBLISH_STEP, CHANNELS_STEP_PUBLISH, "ctr_1");
    instagram_refusal_event_set(0, INSTAGRAM_DRIVER_TIMEOUT, 0);
    memset(&instagram_refusal_input_slot, 0, sizeof instagram_refusal_input_slot);
    instagram_refusal_input_slot.record = &instagram_refusal_record_slot;
    instagram_refusal_input_slot.event = &instagram_refusal_event_slot;
    instagram_refusal_answer_begin();
    instagram_parse_answer(&instagram_refusal_input_slot, &instagram_refusal_outcome_slot.value);
    instagram_refusal_expect(test, OUTCALL_OUTCOME_TIMEOUT);
}

static void t_refuse_http_401_unauthorized(ctest_t *test) {
    instagram_refusal_record_set(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    instagram_refusal_event_set(401, INSTAGRAM_DRIVER_ANSWERED, 1);
    instagram_refusal_run("{}", NULL);
    instagram_refusal_expect(test, OUTCALL_OUTCOME_UNAUTHORIZED);
}

static void t_refuse_http_403_unauthorized(ctest_t *test) {
    instagram_refusal_record_set(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    instagram_refusal_event_set(403, INSTAGRAM_DRIVER_ANSWERED, 1);
    instagram_refusal_run("{}", NULL);
    instagram_refusal_expect(test, OUTCALL_OUTCOME_UNAUTHORIZED);
}

static void t_refuse_http_400_bad_answer(ctest_t *test) {
    instagram_refusal_record_set(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    instagram_refusal_event_set(400, INSTAGRAM_DRIVER_ANSWERED, 1);
    instagram_refusal_run("{}", NULL);
    instagram_refusal_expect(test, OUTCALL_OUTCOME_BAD_ANSWER);
}

static void t_refuse_quota_200_graph_error(ctest_t *test) {
    instagram_refusal_record_set(CHANNELS_OP_CHECK, CHANNELS_STEP_SINGLE, "quota");
    instagram_refusal_event_set(200, INSTAGRAM_DRIVER_ANSWERED, 1);
    instagram_refusal_run("{\"error\":{\"message\":\"expired\",\"code\":190}}", NULL);
    instagram_refusal_expect(test, OUTCALL_OUTCOME_UNAUTHORIZED);
    CHECK_EQ_U64(test, instagram_refusal_done().error_code, 190);
    CHECK_EQ_U64(test, instagram_refusal_outcome_slot.value.refusal_bytes, 7);
}

static void t_refuse_container_200_graph_error(ctest_t *test) {
    instagram_refusal_record_set(CHANNELS_OP_CHECK, CHANNELS_STEP_CONTAINER, "ctr_1");
    instagram_refusal_event_set(200, INSTAGRAM_DRIVER_ANSWERED, 1);
    instagram_refusal_run("{\"error\":{\"message\":\"expired\",\"code\":190}}", NULL);
    instagram_refusal_expect(test, OUTCALL_OUTCOME_UNAUTHORIZED);
    CHECK_EQ_U64(test, instagram_refusal_done().error_code, 190);
}

static void t_refuse_container_missing_id_and_ref(ctest_t *test) {
    instagram_refusal_record_set(CHANNELS_OP_CHECK, CHANNELS_STEP_CONTAINER, NULL);
    instagram_refusal_event_set(200, INSTAGRAM_DRIVER_ANSWERED, 1);
    instagram_refusal_run("{\"status_code\":\"FINISHED\"}", NULL);
    instagram_refusal_expect(test, OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, instagram_refusal_done().remote_id_bytes, 0);
    CHECK_EQ_U64(test, instagram_refusal_outcome_slot.value.permalink_bytes, 0);
}

static void t_refuse_container_id_over_limit(ctest_t *test) {
    instagram_refusal_record_set(CHANNELS_OP_CHECK, CHANNELS_STEP_CONTAINER, "ctr_1");
    instagram_refusal_event_set(200, INSTAGRAM_DRIVER_ANSWERED, 1);
    instagram_refusal_run(
        "{\"status_code\":\"FINISHED\",\"id\":\"12345678901234567890123456789012\"}", NULL);
    instagram_refusal_expect(test, OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, instagram_refusal_outcome_slot.value.container_state, INSTAGRAM_STATUS_FINISHED);
    CHECK_EQ_U64(test, instagram_refusal_done().remote_id_bytes, 0);
}

static void t_refuse_list_200_graph_error(ctest_t *test) {
    instagram_refusal_record_set(CHANNELS_OP_CHECK, CHANNELS_STEP_PUBLISH, NULL);
    instagram_refusal_event_set(200, INSTAGRAM_DRIVER_ANSWERED, 1);
    instagram_refusal_target_ready();
    instagram_refusal_run("{\"error\":{\"message\":\"gone\",\"code\":100}}", &instagram_refusal_target_slot);
    instagram_refusal_expect(test, OUTCALL_OUTCOME_REFUSED);
    CHECK_EQ_U64(test, instagram_refusal_done().error_code, 100);
    CHECK_EQ_U64(test, instagram_refusal_outcome_slot.value.refusal_bytes, 4);
}

static void t_refuse_publish_id_over_limit(ctest_t *test) {
    instagram_refusal_record_set(CHANNELS_OP_PUBLISH_STEP, CHANNELS_STEP_PUBLISH, "ctr_1");
    instagram_refusal_event_set(200, INSTAGRAM_DRIVER_ANSWERED, 1);
    instagram_refusal_run(
        "{\"id\":\"0123456789012345678901234567890123456\"}", NULL);
    instagram_refusal_expect(test, OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, instagram_refusal_done().remote_id_bytes, 0);
    CHECK_EQ_U64(test, instagram_refusal_outcome_slot.value.permalink_bytes, 0);
}

CTEST_SUITE("instagram_refusal_answer",
            {"refuse_null_record_untouched", t_refuse_null_record_untouched},
            {"refuse_null_event_untouched", t_refuse_null_event_untouched},
            {"refuse_null_outcome_ignored", t_refuse_null_outcome_ignored},
            {"refuse_driver_tls_unreachable", t_refuse_driver_tls_unreachable},
            {"refuse_driver_tls_exchanged_unknown", t_refuse_driver_tls_exchanged_unknown},
            {"refuse_driver_timeout", t_refuse_driver_timeout},
            {"refuse_driver_too_large_send", t_refuse_driver_too_large_send},
            {"refuse_driver_too_large_publish_not_exchanged", t_refuse_driver_too_large_publish_not_exchanged},
            {"refuse_driver_bad_answer", t_refuse_driver_bad_answer},
            {"refuse_driver_busy", t_refuse_driver_busy},
            {"refuse_driver_no_room", t_refuse_driver_no_room},
            {"refuse_driver_unknown_code", t_refuse_driver_unknown_code},
            {"refuse_driver_no_secret_resets_exchanged", t_refuse_driver_no_secret_resets_exchanged},
            {"answer_driver_error_without_scratch", t_answer_driver_error_without_scratch},
            {"refuse_http_401_unauthorized", t_refuse_http_401_unauthorized},
            {"refuse_http_403_unauthorized", t_refuse_http_403_unauthorized},
            {"refuse_http_400_bad_answer", t_refuse_http_400_bad_answer},
            {"refuse_quota_200_graph_error", t_refuse_quota_200_graph_error},
            {"refuse_container_200_graph_error", t_refuse_container_200_graph_error},
            {"refuse_container_missing_id_and_ref", t_refuse_container_missing_id_and_ref},
            {"refuse_container_id_over_limit", t_refuse_container_id_over_limit},
            {"refuse_list_200_graph_error", t_refuse_list_200_graph_error},
            {"refuse_publish_id_over_limit", t_refuse_publish_id_over_limit})
