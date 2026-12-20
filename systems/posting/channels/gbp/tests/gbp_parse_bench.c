#include <string.h>

#include "systems/posting/channels/gbp/tests/gbp_parse_bench.h"

enum { GBP_PBENCH_AREA_BYTES = 131072, GBP_PBENCH_JOURNAL_BYTES = 262144, GBP_PBENCH_STEP_BYTES = 131072 };

static _Alignas(8) unsigned char bench_area[GBP_PBENCH_AREA_BYTES];
static _Alignas(8) unsigned char bench_journal[GBP_PBENCH_JOURNAL_BYTES];
static _Alignas(8) unsigned char answer_buf[sizeof(outcall_answered) + OUTCALL_ANSWERED_TAIL_MAX];
static gbp_request_scratch bench_scratch;
static gbp_parse_state bench_state;
static evtest_kit kit;
static bool opened;
static evwire_report last_report;
static evtest_rc last_open_rc;

static const ev_instance bench_instances[] = {
    {.module = &gbp_module, .state = &bench_state, .state_bytes = sizeof bench_state},
};

static const ev_subsystem bench_subsystem = {
    .name = "channels",
    .catalog = &channels_catalog,
    .instances = bench_instances,
    .instance_count = 1,
};

static const ev_kind_ref bench_inputs[] = {
    {.kind = CHANNELS_OUTCALL_GO, .entry = &outcall_go_entry},
    {.kind = CHANNELS_OUTCALL_RESULT, .entry = &outcall_result_entry},
    {.kind = CHANNELS_OUTCALL_DONE, .entry = &outcall_done_entry},
    {.kind = CHANNELS_OUTCALL_ANSWERED, .entry = &outcall_answered_entry},
};

static uint32_t bench_u32(size_t value) {
    uint32_t result = 0;
    if (value > UINT32_MAX) return 0;
    memcpy(&result, &value, sizeof result);
    return result;
}

gbp_parse_input gbp_pbench_input(uint16_t operation, uint16_t status, const char *body) {
    gbp_parse_input input;
    memset(&input, 0, sizeof input);
    input.operation = operation;
    input.answered.go_seq = 55;
    input.answered.status = status;
    input.answered.outcome = GBP_DRIVER_ANSWERED;
    input.answered.exchanged = 1;
    if (body != NULL) {
        input.body = core_str_from_cstr(body);
        input.answered.body_bytes = bench_u32(input.body.len);
    }
    return input;
}

channels_done_arg gbp_pbench_done_of(const outcall_result *result) {
    channels_done_arg done;
    memcpy(&done, result->done_arg, sizeof done);
    return done;
}

bool gbp_pbench_open(void) {
    evtest_config config = {.system_name = "posting", .subsystem = &bench_subsystem, .module = "channels.gbp",
                            .area = bench_area, .area_bytes = sizeof bench_area,
                            .scratch = &bench_scratch, .scratch_bytes = sizeof bench_scratch,
                            .system_number = GBP_PBENCH_SYSTEM};
    evtest_kit_config extra = {.journal = bench_journal, .journal_bytes = sizeof bench_journal,
                               .step_bytes = GBP_PBENCH_STEP_BYTES, .inputs = bench_inputs, .input_count = 4};
    memset(&bench_state, 0, sizeof bench_state);
    if (!opened || evtest_kit_spoiled(&kit)) {
        last_open_rc = evtest_kit_open(&kit, &config, &extra, &last_report);
        opened = last_open_rc == EVTEST_OK;
    }
    if (!opened) return false;
    kit.journal_used = 0;
    return evtest_kit_refold(&kit) == EVTEST_OK;
}

evwire_report gbp_pbench_last_report(void) {
    return last_report;
}

evtest_rc gbp_pbench_last_open_rc(void) {
    return last_open_rc;
}

bool gbp_pbench_start(uint64_t starts) {
    return opened && evtest_kit_start(&kit, starts, 1000000) == EVTEST_OK;
}

uint64_t gbp_pbench_fold_go(uint16_t service, uint16_t operation, uint32_t call) {
    outcall_go outgoing;
    uint64_t seq = evtest_next_seq(&kit.bench);
    evtest_event event;
    memset(&outgoing, 0, sizeof outgoing);
    outgoing.service = service;
    outgoing.operation = operation;
    outgoing.call = call;
    outgoing.attempt = 1;
    event = (evtest_event){.kind = CHANNELS_OUTCALL_GO,
                           .len = sizeof outgoing,
                           .payload = &outgoing,
                           .time_us = 1000000,
                           .stored = true};
    if (evtest_kit_fold(&kit, &event) != EVTEST_OK) return 0;
    return seq;
}

evtest_rc gbp_pbench_step_answered(const outcall_answered *event, core_str_t body) {
    outcall_answered copy = *event;
    evtest_event wrapped;
    if (body.len > OUTCALL_ANSWERED_TAIL_MAX) return EVTEST_INVALID;
    copy.body_bytes = bench_u32(body.len);
    memcpy(answer_buf, &copy, sizeof copy);
    if (body.len > 0) memcpy(answer_buf + sizeof copy, body.ptr, body.len);
    wrapped = (evtest_event){.kind = CHANNELS_OUTCALL_ANSWERED,
                             .len = bench_u32(sizeof copy + body.len),
                             .payload = answer_buf,
                             .time_us = 1000000};
    return evtest_kit_step(&kit, &wrapped);
}

uint32_t gbp_pbench_outputs(void) {
    return evtest_output_count(&kit.bench);
}

bool gbp_pbench_result(outcall_result *out) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (gbp_pbench_outputs() != 1 || !evtest_output(&kit.bench, 0, &head, &payload)) return false;
    if (head.kind != CHANNELS_OUTCALL_RESULT || head.len != sizeof *out) return false;
    memcpy(out, payload, sizeof *out);
    return true;
}

const gbp_parse_state *gbp_pbench_state(void) {
    return &bench_state;
}
