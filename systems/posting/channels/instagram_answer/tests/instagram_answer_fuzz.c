#include <stdlib.h>
#include <string.h>

#include "systems/posting/channels/instagram_answer/instagram_answer.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static instagram_parse_scratch fuzz_scratch;
static instagram_parse_outcome fuzz_outcome;

static void require(bool cond) {
    if (!cond) abort();
}

static bool fuzz_is_quota(const instagram_call_record *rec) {
    return rec->operation == CHANNELS_OP_CHECK && rec->step == CHANNELS_STEP_SINGLE && rec->ref_bytes == 5 &&
           memcmp(rec->ref, "quota", 5) == 0;
}

static void check_ok_invariant(const instagram_call_record *rec, const outcall_answered *event,
                               const instagram_parse_outcome *out) {
    channels_done_arg done;
    if (out->result.outcome != OUTCALL_OUTCOME_OK) return;
    require(event->outcome == INSTAGRAM_DRIVER_ANSWERED);
    require(event->status >= INSTAGRAM_HTTP_OK_MIN && event->status <= INSTAGRAM_HTTP_OK_MAX);
    memcpy(&done, out->result.done_arg, sizeof done);
    if (fuzz_is_quota(rec)) {
        require(done.check_verdict == 0);
        require(done.remote_id_bytes == 0);
        return;
    }
    if (rec->operation == CHANNELS_OP_CHECK) {
        require(done.check_verdict >= CHANNELS_CHECK_PRESENT && done.check_verdict <= CHANNELS_CHECK_MAX);
        if (done.check_verdict == CHANNELS_CHECK_PRESENT) {
            require(instagram_container_id_valid((core_str_t){done.remote_id, done.remote_id_bytes},
                                                 INSTAGRAM_MEDIA_ID_MAX));
        }
        return;
    }
    require(done.remote_id_bytes > 0);
    require(done.remote_id_bytes <= (rec->operation == CHANNELS_OP_SEND
                                         ? INSTAGRAM_CONTAINER_ID_MAX
                                         : INSTAGRAM_MEDIA_ID_MAX));
    require(instagram_container_id_valid((core_str_t){done.remote_id, done.remote_id_bytes},
                                         INSTAGRAM_MEDIA_ID_MAX));
}

static void setup_fuzz_case(const uint8_t *data, instagram_call_record *rec,
                            instagram_check_target *target, outcall_answered *event) {
    static const uint16_t ops[5] = {
        CHANNELS_OP_SEND, CHANNELS_OP_PUBLISH_STEP, CHANNELS_OP_CHECK, CHANNELS_OP_CHECK, CHANNELS_OP_CHECK
    };
    static const uint8_t steps[5] = {
        CHANNELS_STEP_CONTAINER, CHANNELS_STEP_PUBLISH, CHANNELS_STEP_CONTAINER, CHANNELS_STEP_PUBLISH,
        CHANNELS_STEP_SINGLE
    };
    uint8_t mode = (uint8_t)(data[0] % 5u);
    memset(rec, 0, sizeof *rec);
    rec->go_seq = 1;
    rec->operation = ops[mode];
    rec->step = steps[mode];
    if (mode == 4u) {
        rec->ref_bytes = 5;
        memcpy(rec->ref, "quota", 5);
    }
    memset(target, 0, sizeof *target);
    target->has_target = (data[1] & 1u) != 0 ? 1 : 0;
    target->start_utc = 1769889600;
    target->prefix_bytes = 6;
    memcpy(target->prefix, "Wanted", 6);
    memset(event, 0, sizeof *event);
    event->go_seq = 1;
    event->status = (uint16_t)(200u + (data[2] % 400u));
    event->outcome = (uint8_t)(data[3] % 11u);
    event->exchanged = (uint8_t)((data[0] >> 2) & 1u);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    instagram_call_record rec;
    instagram_check_target target;
    outcall_answered event;
    instagram_parse_input input;
    if (size < 4) return 0;
    setup_fuzz_case(data, &rec, &target, &event);
    input.record = &rec;
    input.target = &target;
    input.event = &event;
    input.scratch = &fuzz_scratch;
    input.media_count = size > 4 ? (uint8_t)(data[4] % 5u) : 0;
    input.body = (core_str_t){(const char *)(data + 4), size - 4};
    instagram_parse_answer(&input, &fuzz_outcome);
    check_ok_invariant(&rec, &event, &fuzz_outcome);
    return 0;
}
