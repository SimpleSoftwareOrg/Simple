#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/posting/channels/gbp/gbp_parse.h"

static gbp_parse_scratch fuzz_scratch;
static gbp_parsed fuzz_parsed;

static void check_post_invariant(const gbp_parse_input *input, const gbp_parsed *parsed) {
    channels_done_arg done;
    if (input->operation != CHANNELS_OP_SEND && input->operation != CHANNELS_OP_EDIT) return;
    if (parsed->result.outcome != OUTCALL_OUTCOME_OK) return;
    memcpy(&done, parsed->result.done_arg, sizeof done);
    if (parsed->post_state != GBP_POST_LIVE && parsed->post_state != GBP_POST_PROCESSING) abort();
    if (done.remote_id_bytes == 0 || done.remote_id_bytes > CHANNELS_DONE_REMOTE_ID_MAX) abort();
    if (!gbp_valid_post_name((core_str_t){parsed->remote_name, parsed->remote_name_bytes})) abort();
}

static void check_look_invariant(const gbp_parse_input *input, const gbp_parsed *parsed) {
    channels_done_arg done;
    if (input->operation != CHANNELS_OP_CHECK) return;
    if (parsed->result.outcome != OUTCALL_OUTCOME_OK) return;
    memcpy(&done, parsed->result.done_arg, sizeof done);
    if (done.check_verdict == CHANNELS_CHECK_NONE || done.check_verdict > CHANNELS_CHECK_UNSURE) abort();
    if (input->by_name == 0 && input->has_expect == 0 && done.check_verdict != CHANNELS_CHECK_UNSURE) abort();
    if (done.check_verdict == CHANNELS_CHECK_PRESENT && done.remote_id_bytes == 0) abort();
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static gbp_parse_input input;
    static const uint16_t ops[] = {CHANNELS_OP_SEND, CHANNELS_OP_EDIT, CHANNELS_OP_DELETE, CHANNELS_OP_CHECK,
                                   CHANNELS_OP_TOKEN_REFRESH};
    static const uint16_t statuses[] = {200, 201, 400, 401, 403, 404, 429, 500, 503};
    if (size < 4) return 0;
    memset(&input, 0, sizeof input);
    input.operation = ops[data[0] % 5u];
    input.answered.go_seq = 1;
    input.answered.status = statuses[data[1] % 9u];
    input.answered.outcome = (uint8_t)(data[2] % 11u);
    input.answered.exchanged = (uint8_t)(data[3] & 1u);
    input.body = (core_str_t){(const char *)(data + 4), size - 4};
    input.answered.body_bytes = input.body.len <= UINT32_MAX ? (uint32_t)input.body.len : UINT32_MAX;
    if (input.operation == CHANNELS_OP_CHECK && (data[3] & 2u) != 0) {
        input.has_expect = 1;
        input.expect.title = core_str_from_cstr("Show");
        input.expect.call_start_utc = 1769889600;
        input.expect.has_start = (uint8_t)((data[3] >> 2u) & 1u);
        input.expect.start_local = (gbp_civil){.year = 2026, .month = 2, .day = 1, .hours = 22};
    }
    input.by_name = (uint8_t)((data[3] >> 3u) & 1u);
    gbp_parse_answer(&input, &fuzz_scratch, &fuzz_parsed);
    check_post_invariant(&input, &fuzz_parsed);
    check_look_invariant(&input, &fuzz_parsed);
    return 0;
}
