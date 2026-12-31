#include <string.h>

#include "lib/rt/evplan/evplan.h"
#include "rt/require.h"
#include "systems/posting/channels/gbp/src/gbp_glue.h"
#include "systems/posting/channels/gbp/tests/gbp_parse_bench.h"
#include "systems/posting/channels/chan_sends/tests/chan_sends_kit.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/foreign/posting_foreign.h"
#include "systems/posting/shared/posting_content/posting_content.h"
#include "systems/posting/shared/posting_content/tests/posting_content_kit.h"

enum {
    GBP_PBENCH_STEP_BYTES = 131072,
    GBP_PBENCH_KINDS = 256,
    GBP_PBENCH_REFS = 512,
    GBP_PBENCH_INSTANCES = 8,
    GBP_PBENCH_OUTS = 4,
    GBP_PBENCH_REC_MAX = 4096
};

static _Alignas(8) unsigned char answer_buf[sizeof(outcall_answered) + OUTCALL_ANSWERED_TAIL_MAX];
static unsigned char out_bufs[GBP_PBENCH_OUTS][GBP_PBENCH_REC_MAX];
static ev_head out_heads[GBP_PBENCH_OUTS];
static uint32_t out_count;
static bool slot_open;
static uint16_t pending_kind;
static uint32_t pending_len;
static gbp_request_scratch bench_scratch;
static gbp_parse_state bench_state;
static posting_content_state bench_pc_state;
static chan_sends_state bench_sends_state;
static evplan bench_plan;
static evplan_kind bench_kinds[GBP_PBENCH_KINDS];
static evplan_ref bench_refs[GBP_PBENCH_REFS];
static evplan_instance bench_plan_insts[GBP_PBENCH_INSTANCES];
static bool opened;
static uint64_t next_seq = 1u;
static evwire_report last_report;
static evtest_rc last_open_rc;

static const ev_instance bench_instances[] = {
    {.module = &gbp_module, .state = &bench_state, .state_bytes = sizeof bench_state},
    {.module = &chan_sends_module, .state = &bench_sends_state, .state_bytes = sizeof bench_sends_state},
};

static const ev_instance bench_shared[] = {
    {.module = &posting_content_module, .state = &bench_pc_state, .state_bytes = sizeof bench_pc_state},
};

static const ev_subsystem bench_subsystems[] = {
    {.name = "editorial", .catalog = &editorial_catalog, .instances = NULL, .instance_count = 0},
    {.name = "channels", .catalog = &channels_catalog, .instances = bench_instances, .instance_count = 2},
};

static const ev_kind_ref bench_inputs[] = {
    {.kind = CHANNELS_OUTCALL_GO, .entry = &outcall_go_entry},
    {.kind = CHANNELS_OUTCALL_RESULT, .entry = &outcall_result_entry},
    {.kind = CHANNELS_OUTCALL_DONE, .entry = &outcall_done_entry},
    {.kind = CHANNELS_OUTCALL_ANSWERED, .entry = &outcall_answered_entry},
};

static const ev_system bench_system = {
    .name = "posting", .subsystems = bench_subsystems, .subsystem_count = 2,
    .foreign = &posting_foreign, .shared = bench_shared, .shared_count = 1,
    .inputs = bench_inputs, .input_count = 4, .step_bytes = GBP_PBENCH_STEP_BYTES,
};

static const ev_system *const bench_systems[] = {&bench_system};
static const ev_application bench_app = {.name = "gbp_parse_bench", .systems = bench_systems, .system_count = 1};

static uint32_t bench_u32(size_t value) {
    uint32_t result = 0;
    if (value > UINT32_MAX) return 0;
    memcpy(&result, &value, sizeof result);
    return result;
}

static unsigned char *fake_reserve(ev_out *evout, uint16_t kind, uint32_t len) {
    (void)evout;
    if (slot_open || out_count >= GBP_PBENCH_OUTS || len > GBP_PBENCH_REC_MAX) return NULL;
    slot_open = true;
    pending_kind = kind;
    pending_len = len;
    memset(out_bufs[out_count], 0, len);
    return out_bufs[out_count];
}

static void fake_commit(ev_out *evout) {
    (void)evout;
    if (!slot_open || out_count >= GBP_PBENCH_OUTS) return;
    slot_open = false;
    out_heads[out_count] = (ev_head){.kind = pending_kind, .len = pending_len, .seq = next_seq};
    next_seq += 1u;
    out_count += 1u;
}

static void *fake_scratch(ev_out *evout, uint32_t *bytes) {
    (void)evout;
    *bytes = sizeof bench_scratch;
    return &bench_scratch;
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
    evwire_report report;
    evplan_args args = {.application = &bench_app, .mode = EVWIRE_BENCH,
                        .tables = {bench_kinds, GBP_PBENCH_KINDS, bench_refs, GBP_PBENCH_REFS,
                                   bench_plan_insts, GBP_PBENCH_INSTANCES}};
    memset(&bench_state, 0, sizeof bench_state);
    memset(&bench_pc_state, 0, sizeof bench_pc_state);
    memset(&bench_sends_state, 0, sizeof bench_sends_state);
    out_count = 0;
    slot_open = false;
    next_seq = 1u;
    if (!opened) {
        evplan_rc res = evplan_build(&bench_plan, &args, &report);
        last_report = report;
        last_open_rc = res == EVPLAN_OK ? EVTEST_OK : EVTEST_INVALID;
        opened = res == EVPLAN_OK;
    }
    return opened;
}

evwire_report gbp_pbench_last_report(void) {
    return last_report;
}

evtest_rc gbp_pbench_last_open_rc(void) {
    return last_open_rc;
}

bool gbp_pbench_start(uint64_t starts) {
    ev_started event = {.starts = starts};
    ev_head head = {.kind = EV_KIND_STARTED, .len = sizeof event, .seq = next_seq++, .time_us = 1000000};
    if (!opened) return false;
    gbp_calls_on_rt_started(&bench_state, &head, &event);
    return true;
}

uint64_t gbp_pbench_fold_go(uint16_t service, uint16_t operation, uint32_t call) {
    return gbp_pbench_fold_go_ref(service, operation, call, "");
}

static void bench_put_ref(channels_call_arg *arg, const char *ref) {
    size_t ref_bytes = strlen(ref);
    if (ref_bytes > CHANNELS_CALL_REF_MAX) return;
    memcpy(&arg->ref_bytes, &ref_bytes, sizeof arg->ref_bytes);
    memcpy(arg->ref, ref, ref_bytes);
}

uint64_t gbp_pbench_fold_go_ref(uint16_t service, uint16_t operation, uint32_t call, const char *ref) {
    outcall_go outgoing;
    channels_call_arg arg;
    ev_head head;
    memset(&outgoing, 0, sizeof outgoing);
    memset(&arg, 0, sizeof arg);
    arg.pub_id[0] = 0x47u;
    arg.channel = GBP_CHANNEL_SLOT;
    bench_put_ref(&arg, ref);
    outgoing.service = service;
    outgoing.operation = operation;
    outgoing.call = call;
    outgoing.attempt = 1;
    memcpy(outgoing.arg, &arg, sizeof arg);
    head = (ev_head){.kind = CHANNELS_OUTCALL_GO, .len = sizeof outgoing, .seq = next_seq, .time_us = 1000000};
    next_seq += 1u;
    gbp_calls_on_outcall_go(&bench_state, &head, &outgoing);
    return head.seq;
}

static void gbp_pbench_seed_event(const char *title) {
    posting_content_event *event_row = &bench_pc_state.events[0];
    size_t title_raw = strlen(title);
    uint8_t title_len = 0u;
    if (title_raw <= CALENDAR_TEXT_MAX) memcpy(&title_len, &title_raw, sizeof title_len);
    event_row->used = 1u;
    event_row->has_name = 1u;
    event_row->has_core = 1u;
    event_row->event_id[0] = 0x52u;
    event_row->name_len = title_len;
    event_row->start_utc = GBP_PBENCH_EVENT_UTC;
    event_row->end_utc = GBP_PBENCH_EVENT_UTC + 3600;
    bench_pc_state.has_zone = 1u;
    bench_pc_state.zone.std_offset_s = GBP_PBENCH_OFFSET_S;
    bench_pc_state.zone.dst_offset_s = GBP_PBENCH_OFFSET_S;
    if (title_len > 0) memcpy(event_row->name, title, title_len);
}

void gbp_pbench_seed_start(int64_t from_utc) {
    static const uint8_t pub_id[CHANNELS_ID_BYTES] = {0x47u};
    memset(&bench_sends_state, 0, sizeof bench_sends_state);
    if (from_utc > 0) chan_sends_kit_from(&bench_sends_state, pub_id, from_utc);
}

posting_content_state *gbp_pbench_content(void) {
    return &bench_pc_state;
}

void gbp_pbench_seed_content(const char *title, uint8_t approved) {
    posting_content_post *post = &bench_pc_state.posts[0];
    posting_content_pub *pub = &bench_pc_state.pubs[0];
    memset(&bench_pc_state, 0, sizeof bench_pc_state);
    *post = (posting_content_post){.used = 1u, .revision = 1u, .channel = GBP_CHANNEL_SLOT, .lang = {'e', 'n'},
                                   .text_bytes = 4u, .text = "Text",
                                   .state = approved != 0 ? EDITORIAL_POST_APPROVED_STATE : EDITORIAL_POST_DRAFT,
                                   .has_approval = approved};
    post->post_id[0] = 0x51u;
    post->event_id[0] = 0x52u;
    *pub = (posting_content_pub){.used = 1u, .revision = 1u, .channel = GBP_CHANNEL_SLOT, .order = 1000u};
    pub->pub_id[0] = 0x47u;
    pub->post_id[0] = 0x51u;
    gbp_pbench_seed_event(title);
    gbp_pbench_seed_start(1);
    rigor_require(posting_content_kit_approve_held(&bench_pc_state, post->post_id));
}

bool gbp_pbench_seed_service(void) {
    posting_content_channel *channel = &bench_pc_state.channels[GBP_CHANNEL_SLOT - 1u];
    channel->has_desc = 1u;
    channel->desc.channel = GBP_CHANNEL_SLOT;
    channel->desc.service = GBP_SERVICE;
    return posting_content_kit_approve_held(&bench_pc_state, bench_pc_state.posts[0].post_id);
}

evtest_rc gbp_pbench_step_answered(const outcall_answered *event, core_str_t body) {
    return gbp_pbench_step_answered_declared(event, body, bench_u32(body.len));
}

static void bench_fill_reads(ev_view_read reads[3]) {
    reads[0] = (ev_view_read){&bench_pc_state, bench_u32(sizeof bench_pc_state), 0};
    reads[1] = (ev_view_read){&bench_state, bench_u32(sizeof bench_state), 0};
    reads[2] = (ev_view_read){&bench_sends_state, bench_u32(sizeof bench_sends_state), 0};
}

static const ev_out_ops fake_out_ops = {.reserve = fake_reserve, .commit = fake_commit, .scratch = fake_scratch};

evtest_rc gbp_pbench_step_answered_declared(const outcall_answered *event, core_str_t tail,
                                            uint32_t declared_bytes) {
    outcall_answered copy = *event;
    ev_view_read reads[3];
    ev_view evview = {.reads = reads, .read_count = 3,
                      .tail = (const unsigned char *)tail.ptr, .tail_bytes = bench_u32(tail.len)};
    ev_head head;
    ev_out evout = {.ops = &fake_out_ops, .host = NULL};
    if (tail.len > OUTCALL_ANSWERED_TAIL_MAX) return EVTEST_INVALID;
    bench_fill_reads(reads);
    copy.body_bytes = declared_bytes;
    memcpy(answer_buf, &copy, sizeof copy);
    if (tail.len > 0) memcpy(answer_buf + sizeof copy, tail.ptr, tail.len);
    head = (ev_head){.kind = CHANNELS_OUTCALL_ANSWERED, .len = bench_u32(sizeof copy + tail.len),
                     .seq = next_seq, .time_us = 1000000};
    next_seq += 1u;
    out_count = 0;
    slot_open = false;
    gbp_on_outcall_answered(&evview, &head, &copy, &evout);
    return EVTEST_OK;
}

uint32_t gbp_pbench_outputs(void) {
    return out_count;
}

bool gbp_pbench_output(uint32_t index, ev_head *head, const unsigned char **payload) {
    if (index >= out_count) return false;
    *head = out_heads[index];
    *payload = out_bufs[index];
    return true;
}

bool gbp_pbench_result(outcall_result *out) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (gbp_pbench_outputs() != 1 || !gbp_pbench_output(0, &head, &payload)) return false;
    if (head.kind != CHANNELS_OUTCALL_RESULT || head.len != sizeof *out) return false;
    memcpy(out, payload, sizeof *out);
    return true;
}

const gbp_parse_state *gbp_pbench_state(void) {
    return &bench_state;
}
