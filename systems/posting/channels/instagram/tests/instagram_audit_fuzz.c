#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/posting/channels/instagram/tests/instagram_bench.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static instagram_parse_scratch instagram_audit_fuzz_scratch;
static instagram_parse_outcome instagram_audit_fuzz_outcome;
static instagram_call_record instagram_audit_fuzz_record;
static instagram_check_target instagram_audit_fuzz_target;
static outcall_answered instagram_audit_fuzz_event;
static instagram_parse_input instagram_audit_fuzz_input;
static instagram_state instagram_audit_fuzz_state;
static bench_host instagram_audit_fuzz_host;

static void instagram_audit_fuzz_require(bool condition) {
    if (!condition) abort();
}

static void instagram_audit_fuzz_check_publish(const instagram_call_record *record,
                                               const channels_done_arg *done) {
    size_t max_bytes = record->operation == CHANNELS_OP_SEND
                           ? INSTAGRAM_CONTAINER_ID_MAX : INSTAGRAM_MEDIA_ID_MAX;
    instagram_audit_fuzz_require(done->remote_id_bytes > 0);
    instagram_audit_fuzz_require(done->remote_id_bytes <= max_bytes);
    instagram_audit_fuzz_require(instagram_container_id_valid(
        (core_str_t){done->remote_id, done->remote_id_bytes}, max_bytes));
}

static void instagram_audit_fuzz_check_container(const instagram_parse_outcome *outcome,
                                                 const channels_done_arg *done) {
    instagram_audit_fuzz_require(outcome->container_state >= INSTAGRAM_STATUS_IN_PROGRESS);
    instagram_audit_fuzz_require(outcome->container_state <= INSTAGRAM_STATUS_PUBLISHED);
    instagram_audit_fuzz_require(done->error_code == (uint32_t)outcome->container_state);
    if (done->check_verdict == CHANNELS_CHECK_PRESENT) {
        instagram_audit_fuzz_require(done->remote_id_bytes > 0);
        instagram_audit_fuzz_require(done->remote_id_bytes <= INSTAGRAM_MEDIA_ID_MAX);
        instagram_audit_fuzz_require(instagram_container_id_valid(
            (core_str_t){done->remote_id, done->remote_id_bytes}, INSTAGRAM_MEDIA_ID_MAX));
    } else {
        instagram_audit_fuzz_require(done->check_verdict == CHANNELS_CHECK_UNSURE ||
                                     done->check_verdict == CHANNELS_CHECK_ABSENT);
    }
}

static void instagram_audit_fuzz_check_list(const instagram_parse_outcome *outcome,
                                            const channels_done_arg *done) {
    instagram_audit_fuzz_require(done->check_verdict >= CHANNELS_CHECK_PRESENT);
    instagram_audit_fuzz_require(done->check_verdict <= CHANNELS_CHECK_MAX);
    if (done->check_verdict != CHANNELS_CHECK_PRESENT) return;
    instagram_audit_fuzz_require(done->remote_id_bytes > 0);
    instagram_audit_fuzz_require(done->remote_id_bytes <= INSTAGRAM_MEDIA_ID_MAX);
    instagram_audit_fuzz_require(instagram_container_id_valid(
        (core_str_t){done->remote_id, done->remote_id_bytes}, INSTAGRAM_MEDIA_ID_MAX));
    instagram_audit_fuzz_require(outcome->permalink_bytes <= INSTAGRAM_PERMALINK_MAX);
    if (outcome->permalink_bytes == 0) return;
    instagram_audit_fuzz_require(outcome->permalink_bytes >= 8u);
    instagram_audit_fuzz_require(memcmp(outcome->permalink, "https://", 8u) == 0);
}

static void instagram_audit_fuzz_check_ok(const instagram_parse_input *input,
                                          const instagram_parse_outcome *outcome) {
    channels_done_arg done;
    uint8_t expected_flags = input->event->exchanged != 0
                                 ? CHANNELS_DONE_FLAG_EXCHANGED : CHANNELS_DONE_FLAG_NOT_SENT;
    memcpy(&done, outcome->result.done_arg, sizeof done);
    instagram_audit_fuzz_require(input->event->outcome == INSTAGRAM_DRIVER_ANSWERED);
    instagram_audit_fuzz_require(input->event->status >= INSTAGRAM_HTTP_OK_MIN);
    instagram_audit_fuzz_require(input->event->status <= INSTAGRAM_HTTP_OK_MAX);
    instagram_audit_fuzz_require(outcome->result.http_status == input->event->status);
    instagram_audit_fuzz_require(outcome->result.exchanged ==
                                 (input->event->exchanged != 0 ? 1u : 0u));
    instagram_audit_fuzz_require(done.flags == expected_flags);
    if (instagram_call_is_quota(input->record)) {
        instagram_audit_fuzz_require(done.check_verdict == 0);
        instagram_audit_fuzz_require(done.remote_id_bytes == 0);
        return;
    }
    if (input->record->operation == CHANNELS_OP_CHECK &&
        input->record->step == CHANNELS_STEP_CONTAINER) {
        instagram_audit_fuzz_check_container(outcome, &done);
        return;
    }
    if (input->record->operation == CHANNELS_OP_CHECK) {
        instagram_audit_fuzz_check_list(outcome, &done);
        return;
    }
    instagram_audit_fuzz_check_publish(input->record, &done);
}

static void instagram_audit_fuzz_check(const instagram_parse_input *input,
                                       const instagram_parse_outcome *outcome) {
    instagram_audit_fuzz_require(outcome->result.http_status <= CHANNELS_HTTP_STATUS_MAX);
    instagram_audit_fuzz_require(outcome->result.retry_after_s <= CHANNELS_WAIT_MAX_S);
    if (outcome->result.outcome == OUTCALL_OUTCOME_OK) {
        instagram_audit_fuzz_check_ok(input, outcome);
        return;
    }
    if (input->event->outcome != INSTAGRAM_DRIVER_ANSWERED ||
        input->event->status < INSTAGRAM_HTTP_OK_MIN ||
        input->event->status > INSTAGRAM_HTTP_OK_MAX) {
        instagram_audit_fuzz_require(outcome->result.outcome != OUTCALL_OUTCOME_OK);
    }
}

static void instagram_audit_fuzz_setup_call(const uint8_t *data) {
    static const uint16_t ops[4] = {
        CHANNELS_OP_SEND, CHANNELS_OP_PUBLISH_STEP, CHANNELS_OP_CHECK, CHANNELS_OP_EDIT
    };
    memset(&instagram_audit_fuzz_record, 0, sizeof instagram_audit_fuzz_record);
    instagram_audit_fuzz_record.go_seq = 90;
    instagram_audit_fuzz_record.call = 7;
    instagram_audit_fuzz_record.operation = ops[data[0] % 4u];
    instagram_audit_fuzz_record.step = (uint8_t)(data[1] % 4u);
    if (instagram_audit_fuzz_record.operation == CHANNELS_OP_CHECK) {
        instagram_audit_fuzz_record.ref_bytes = 5;
        memcpy(instagram_audit_fuzz_record.ref, "quota", 5);
    } else if (instagram_audit_fuzz_record.operation == CHANNELS_OP_PUBLISH_STEP) {
        instagram_audit_fuzz_record.ref_bytes = 5;
        memcpy(instagram_audit_fuzz_record.ref, "ctr_1", 5);
    }
}

static void instagram_audit_fuzz_setup_answer(const uint8_t *data) {
    static const uint16_t statuses[13] = {
        200, 201, 204, 299, 300, 400, 401, 403, 404, 429, 500, 503, 599
    };
    static const char wanted[] = "Wanted caption";
    size_t prefix_len;
    memset(&instagram_audit_fuzz_target, 0, sizeof instagram_audit_fuzz_target);
    instagram_audit_fuzz_target.has_target = (uint8_t)(data[2] & 1u);
    instagram_audit_fuzz_target.start_utc = 1769889600;
    instagram_audit_fuzz_target.prefix_bytes = (uint8_t)((data[2] >> 1u) % 65u);
    prefix_len = instagram_audit_fuzz_target.prefix_bytes <= sizeof wanted - 1u
                     ? instagram_audit_fuzz_target.prefix_bytes : sizeof wanted - 1u;
    memcpy(instagram_audit_fuzz_target.prefix, wanted, prefix_len);
    memset(&instagram_audit_fuzz_event, 0, sizeof instagram_audit_fuzz_event);
    instagram_audit_fuzz_event.go_seq = 90;
    instagram_audit_fuzz_event.status = statuses[data[3] % 13u];
    instagram_audit_fuzz_event.outcome = (uint8_t)(data[4] % 11u);
    instagram_audit_fuzz_event.exchanged = (uint8_t)(data[5] & 1u);
    instagram_audit_fuzz_event.retry_after_s = (uint32_t)data[6] * 200u;
    memset(&instagram_audit_fuzz_input, 0, sizeof instagram_audit_fuzz_input);
    instagram_audit_fuzz_input.record = &instagram_audit_fuzz_record;
    instagram_audit_fuzz_input.target = &instagram_audit_fuzz_target;
    instagram_audit_fuzz_input.event = &instagram_audit_fuzz_event;
    instagram_audit_fuzz_input.scratch = &instagram_audit_fuzz_scratch;
    instagram_audit_fuzz_input.media_count = (uint8_t)(data[6] % 6u);
}

static void instagram_audit_fuzz_make_go(outcall_go *go_event) {
    channels_call_arg arg;
    memset(go_event, 0, sizeof *go_event);
    memset(&arg, 0, sizeof arg);
    go_event->starts = 1;
    go_event->call = 7;
    go_event->service = INSTAGRAM_SERVICE;
    go_event->operation = instagram_audit_fuzz_record.operation;
    go_event->budget_ms = 10000;
    go_event->attempt = 1;
    arg.pub_id[0] = 0xAAu;
    arg.revision = 1;
    arg.channel = 5;
    arg.step = instagram_audit_fuzz_record.step;
    arg.ref_bytes = instagram_audit_fuzz_record.ref_bytes;
    memcpy(arg.ref, instagram_audit_fuzz_record.ref, arg.ref_bytes);
    memcpy(go_event->arg, &arg, sizeof arg);
}

static void instagram_audit_fuzz_run_module(core_str_t body) {
    ev_head go_head = bench_make_head(CHANNELS_OUTCALL_GO, 90, 1769889600);
    ev_head ans_head = bench_make_head(CHANNELS_OUTCALL_ANSWERED, 91, 1769889601);
    outcall_go go_event;
    outcall_answered answer = instagram_audit_fuzz_event;
    instagram_audit_fuzz_make_go(&go_event);
    memset(&instagram_audit_fuzz_state, 0, sizeof instagram_audit_fuzz_state);
    bench_host_fold(&instagram_2_module, &instagram_audit_fuzz_state, &go_head, &go_event);
    memset(&instagram_audit_fuzz_host, 0, sizeof instagram_audit_fuzz_host);
    instagram_audit_fuzz_host.calls = &instagram_audit_fuzz_state.calls;
    instagram_audit_fuzz_host.tail = body;
    answer.go_seq = 90;
    answer.body_bytes = posting_media_to_u32(body.len);
    ans_head.len = sizeof answer;
    (void)bench_host_run_handler(&instagram_audit_fuzz_host, &instagram_2_module, &ans_head, &answer);
    instagram_audit_fuzz_require(instagram_audit_fuzz_host.count <= 2u);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static const size_t header_bytes = 7u;
    size_t body_len;
    core_str_t body;
    if (size < header_bytes) return 0;
    instagram_audit_fuzz_setup_call(data);
    instagram_audit_fuzz_setup_answer(data);
    body_len = size - header_bytes;
    if (body_len > 1048576u) body_len = 1048576u;
    body = (core_str_t){(const char *)(data + header_bytes), body_len};
    instagram_audit_fuzz_input.body = body;
    memset(&instagram_audit_fuzz_outcome, 0, sizeof instagram_audit_fuzz_outcome);
    instagram_parse_answer(&instagram_audit_fuzz_input, &instagram_audit_fuzz_outcome);
    instagram_audit_fuzz_check(&instagram_audit_fuzz_input, &instagram_audit_fuzz_outcome);
    instagram_audit_fuzz_run_module(body);
    return 0;
}
