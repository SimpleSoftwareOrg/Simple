#include <string.h>

#include "systems/posting/channels/gbp/tests/gbp_request_bench.h"

enum { GBP_BENCH_AREA_BYTES = 131072, GBP_BENCH_JOURNAL_BYTES = 262144, GBP_BENCH_STEP_BYTES = 131072 };

const char gbp_fx_account[] = "100001";
const char gbp_fx_location[] = "200002";
const char gbp_fx_client_id[] = "fake-client&id=1";
const char gbp_fx_client_secret[] = "fake-secret%val+2";
const char gbp_fx_refresh_token[] = "fake-refresh tok/3";
const char gbp_fx_access_token[] = "fake-access-token-0001";
const char gbp_fx_remote_name[] = "accounts/100001/locations/200002/localPosts/post-abc_1";

static const gbp_bench_secrets default_secrets = {
    .name = {"GBP_ACCOUNT_ID", "GBP_LOCATION_ID", "GBP_CLIENT_ID", "GBP_CLIENT_SECRET", "GBP_REFRESH_TOKEN",
             "access_token"},
    .value = {gbp_fx_account, gbp_fx_location, gbp_fx_client_id, gbp_fx_client_secret, gbp_fx_refresh_token,
              gbp_fx_access_token},
    .taken = {false, false, false, false, false, true},
};

static char path_room[GBP_BENCH_PATH_ROOM];
static char auth_room[GBP_BENCH_AUTH_ROOM];
static char body_room[GBP_BENCH_BODY_ROOM];
static _Alignas(8) unsigned char bench_area[GBP_BENCH_AREA_BYTES];
static _Alignas(8) unsigned char bench_journal[GBP_BENCH_JOURNAL_BYTES];
static gbp_request_scratch bench_scratch;
static gbp_parse_state bench_state;
static evtest_kit kit;
static bool opened;
static uint64_t last_go_seq;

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
    {.kind = CHANNELS_OUTCALL_ANSWERED, .entry = &outcall_answered_entry},
};

gbp_request_call gbp_bench_call_of(uint16_t operation, uint64_t go_seq) {
    gbp_request_call call;
    memset(&call, 0, sizeof call);
    call.go_seq = go_seq;
    call.outgoing.starts = 1;
    call.outgoing.start_by_us = 1000000;
    call.outgoing.deadline_us = 11000000;
    call.outgoing.call = GBP_BENCH_CALL_NUM;
    call.outgoing.service = GBP_SERVICE;
    call.outgoing.operation = operation;
    call.outgoing.budget_ms = GBP_BENCH_BUDGET_MS;
    call.outgoing.attempt = 1;
    return call;
}

gbp_post_input gbp_bench_post(void) {
    gbp_post_input input;
    memset(&input, 0, sizeof input);
    input.lang = core_str_from_cstr("en");
    input.summary = core_str_from_cstr("Saturday night live band");
    input.title = core_str_from_cstr("Winter Show");
    input.start_utc = GBP_BENCH_START_UTC;
    input.end_utc = GBP_BENCH_END_UTC;
    input.start_offset_s = GBP_BENCH_OFFSET_S;
    input.end_offset_s = GBP_BENCH_OFFSET_S;
    input.has_local_time = 1;
    return input;
}

static core_str_t take_slice(const unsigned char *tail, uint64_t *offset, uint64_t len) {
    core_str_t slice = {(const char *)tail + *offset, (size_t)len};
    *offset += len;
    return slice;
}

bool gbp_bench_parts_of(const outcall_request *fixed, const unsigned char *tail, uint32_t tail_len,
                        gbp_bench_parts *parts) {
    uint64_t offset = 0;
    uint64_t sum = (uint64_t)fixed->method_bytes + fixed->host_bytes + fixed->path_bytes + fixed->type_bytes +
                   fixed->auth_bytes + fixed->capture_bytes + fixed->body_bytes;
    if (sum != tail_len) return false;
    parts->method = take_slice(tail, &offset, fixed->method_bytes);
    parts->host = take_slice(tail, &offset, fixed->host_bytes);
    parts->path = take_slice(tail, &offset, fixed->path_bytes);
    parts->type = take_slice(tail, &offset, fixed->type_bytes);
    parts->auth = take_slice(tail, &offset, fixed->auth_bytes);
    parts->capture = take_slice(tail, &offset, fixed->capture_bytes);
    parts->body = take_slice(tail, &offset, fixed->body_bytes);
    return true;
}

static core_str_t lookup(const void *context, core_str_t name, bool taken) {
    const gbp_bench_secrets *secrets = context;
    for (size_t idx = 0; idx < GBP_BENCH_SECRETS; idx++) {
        if (secrets->name[idx] == NULL || secrets->value[idx] == NULL || secrets->taken[idx] != taken) continue;
        if (core_str_eq(name, core_str_from_cstr(secrets->name[idx]))) {
            return core_str_from_cstr(secrets->value[idx]);
        }
    }
    return (core_str_t){NULL, 0};
}

static cred_rc fill_one(core_str_t tpl, uint32_t most, const gbp_bench_secrets *secrets, core_str_t *out) {
    cred_source source = {.lookup = lookup, .context = secrets};
    static cred_filled filled;
    core_buf_t buf;
    char *room = most == CRED_PATH_MAX ? path_room : (most == CRED_AUTHORIZATION_MAX ? auth_room : body_room);
    size_t cap = most == CRED_PATH_MAX ? sizeof path_room
                                       : (most == CRED_AUTHORIZATION_MAX ? sizeof auth_room : sizeof body_room);
    memset(&filled, 0, sizeof filled);
    if (!core_buf_init(&buf, room, cap)) return CRED_MALFORMED;
    filled.out = &buf;
    filled.most = most;
    if (cred_fill(tpl, &source, &filled) != CRED_OK) return CRED_NO_SECRET;
    *out = core_buf_str(&buf);
    return CRED_OK;
}

bool gbp_bench_fill_parts(const gbp_bench_secrets *secrets, gbp_bench_sent *sent) {
    if (fill_one(sent->parts.path, CRED_PATH_MAX, secrets, &sent->path) != CRED_OK) return false;
    if (fill_one(sent->parts.auth, CRED_AUTHORIZATION_MAX, secrets, &sent->auth) != CRED_OK) return false;
    return fill_one(sent->parts.body, CRED_BODY_MAX, secrets, &sent->body) == CRED_OK;
}

const gbp_bench_secrets *gbp_bench_default_secrets(void) {
    return &default_secrets;
}

bool gbp_bench_holds(const void *bytes, size_t count, const char *needle) {
    size_t len = strlen(needle);
    const unsigned char *base = bytes;
    if (len == 0 || count < len) return false;
    for (size_t pos = 0; pos + len <= count; pos++) {
        if (memcmp(base + pos, needle, len) == 0) return true;
    }
    return false;
}

bool gbp_bench_str_is(core_str_t text, const char *want) {
    return core_str_eq(text, core_str_from_cstr(want));
}

bool gbp_bench_open(void) {
    evtest_config config = {.system_name = "posting", .subsystem = &bench_subsystem, .module = "channels.gbp",
                            .area = bench_area, .area_bytes = sizeof bench_area,
                            .scratch = &bench_scratch, .scratch_bytes = sizeof bench_scratch,
                            .system_number = GBP_BENCH_SYSTEM};
    evtest_kit_config extra = {.journal = bench_journal, .journal_bytes = sizeof bench_journal,
                               .step_bytes = GBP_BENCH_STEP_BYTES, .inputs = bench_inputs, .input_count = 2};
    memset(&bench_state, 0, sizeof bench_state);
    if (!opened || evtest_kit_spoiled(&kit)) opened = evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
    if (!opened) return false;
    kit.journal_used = 0;
    last_go_seq = 0;
    return evtest_kit_refold(&kit) == EVTEST_OK;
}

evtest_rc gbp_bench_step_go(const outcall_go *outgoing) {
    evtest_event event = {.kind = CHANNELS_OUTCALL_GO, .len = sizeof *outgoing, .payload = outgoing, .time_us = 1000000};
    last_go_seq = evtest_next_seq(&kit.bench);
    return evtest_kit_step(&kit, &event);
}

uint32_t gbp_bench_outputs(void) {
    return evtest_output_count(&kit.bench);
}

bool gbp_bench_output(uint32_t index, ev_head *head, const unsigned char **payload) {
    return evtest_output(&kit.bench, index, head, payload);
}

bool gbp_bench_is_refused(uint64_t go_seq) {
    ev_head head;
    const unsigned char *payload = NULL;
    outcall_result result;
    channels_done_arg done;
    if (gbp_bench_outputs() != 1 || !gbp_bench_output(0, &head, &payload)) return false;
    if (head.kind != CHANNELS_OUTCALL_RESULT || head.len != sizeof result) return false;
    memcpy(&result, payload, sizeof result);
    memcpy(&done, result.done_arg, sizeof done);
    return result.go_seq == go_seq && result.outcome == OUTCALL_OUTCOME_REFUSED && result.exchanged == 0 &&
           result.http_status == 0 && done.flags == CHANNELS_DONE_FLAG_NOT_SENT;
}

uint64_t gbp_bench_last_seq(void) {
    return last_go_seq;
}
