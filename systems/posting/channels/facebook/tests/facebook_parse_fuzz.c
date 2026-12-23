#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/channels/facebook/facebook_parse.h"

static facebook_parse_work fuzz_work;

static void check_send_invariant(const facebook_parse_output *out, bool is_photo) {
    if (out->result.outcome != OUTCALL_OUTCOME_OK) return;
    if (out->done_arg.remote_id_bytes == 0 || out->done_arg.remote_id_bytes > CHANNELS_DONE_REMOTE_ID_MAX) {
        __builtin_trap();
    }
    if (!facebook_is_compound_post_id((core_str_t){out->done_arg.remote_id, out->done_arg.remote_id_bytes})) {
        __builtin_trap();
    }
    (void)is_photo;
}

static void check_check_invariant(const facebook_parse_output *out) {
    if (out->result.outcome != OUTCALL_OUTCOME_OK) return;
    if (out->done_arg.check_verdict < CHANNELS_CHECK_PRESENT || out->done_arg.check_verdict > CHANNELS_CHECK_MAX) {
        __builtin_trap();
    }
    if (out->done_arg.check_verdict == CHANNELS_CHECK_PRESENT) {
        if (out->done_arg.remote_id_bytes == 0 || out->done_arg.remote_id_bytes > CHANNELS_DONE_REMOTE_ID_MAX) {
            __builtin_trap();
        }
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static const uint16_t statuses[] = {200, 201, 400, 401, 403, 429, 500, 503, 302};
    static facebook_parse_input input;
    facebook_parse_output out;
    size_t body_off = size >= 4 ? 4 : size;
    if (size < 4) return 0;
    memset(&input, 0, sizeof input);
    input.go_seq = 1;
    input.call_start_us = 1769889600000000;
    input.operation = (uint16_t)(1u + (data[0] % 4u));
    input.http_status = statuses[data[1] % (sizeof statuses / sizeof statuses[0])];
    input.driver_outcome = (uint8_t)(data[2] % 11u);
    input.exchanged = (uint8_t)(data[3] & 1u);
    input.is_photo = (data[3] & 2u) != 0;
    input.prefix_bytes = 5;
    memcpy(input.prefix, "Event", 5);
    input.body = (core_str_t){(const char *)(data + body_off), size - body_off};
    facebook_parse_answer(&input, &fuzz_work, &out);
    if (input.driver_outcome != 0 || input.http_status < 200u || input.http_status > 299u) {
        if (out.result.outcome == OUTCALL_OUTCOME_OK) __builtin_trap();
    }
    if (input.operation == CHANNELS_OP_SEND) check_send_invariant(&out, input.is_photo);
    if (input.operation == CHANNELS_OP_CHECK) check_check_invariant(&out);
    return 0;
}
