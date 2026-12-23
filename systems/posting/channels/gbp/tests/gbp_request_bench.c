#include <string.h>

#include "lib/rt/evplan/evplan.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"
#include "systems/posting/channels/gbp/tests/gbp_request_bench.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/foreign/posting_foreign.h"
#include "systems/posting/channels/chan_sends/tests/chan_sends_kit.h"
#include "systems/posting/shared/posting_content/posting_content.h"
#include "systems/posting/shared/posting_content/tests/posting_content_kit.h"

enum {
    GBP_BENCH_STEP_BYTES = 131072,
    GBP_BENCH_KINDS = 256,
    GBP_BENCH_REFS = 512,
    GBP_BENCH_INSTANCES = 8,
    GBP_BENCH_OUTS = 4,
    GBP_BENCH_REC_MAX = 20480
};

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
static unsigned char out_bufs[GBP_BENCH_OUTS][GBP_BENCH_REC_MAX];
static ev_head out_heads[GBP_BENCH_OUTS];
static uint32_t out_count;
static bool slot_open;
static uint16_t pending_kind;
static uint32_t pending_len;
static gbp_request_scratch bench_scratch;
static gbp_state bench_state;
static posting_content_state bench_pc_state;
static chan_sends_state bench_sends_state;
static evplan bench_plan;
static evplan_kind bench_kinds[GBP_BENCH_KINDS];
static evplan_ref bench_refs[GBP_BENCH_REFS];
static evplan_instance bench_plan_insts[GBP_BENCH_INSTANCES];
static bool opened;
static bool small_scratch;
static uint64_t next_seq = 1u;
static int64_t bench_now_us = 1000000;
static uint64_t last_go_seq;
static const uint8_t bench_pub_id[CHANNELS_ID_BYTES] = {0x47u, 0x42u, 0x50u, 0x01u};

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
    {.kind = CHANNELS_OUTCALL_ANSWERED, .entry = &outcall_answered_entry},
};

static const ev_system bench_system = {
    .name = "posting", .subsystems = bench_subsystems, .subsystem_count = 2,
    .foreign = &posting_foreign, .shared = bench_shared, .shared_count = 1,
    .inputs = bench_inputs, .input_count = 2, .step_bytes = GBP_BENCH_STEP_BYTES,
};

static const ev_system *const bench_systems[] = {&bench_system};
static const ev_application bench_app = {.name = "gbp_req_bench", .systems = bench_systems, .system_count = 1};

static uint8_t bench_u8(size_t val) {
    uint8_t res = 0;
    size_t capped = val <= UINT8_MAX ? val : UINT8_MAX;
    memcpy(&res, &capped, sizeof res);
    return res;
}

static uint16_t bench_u16(size_t val) {
    uint16_t res = 0;
    size_t capped = val <= UINT16_MAX ? val : UINT16_MAX;
    memcpy(&res, &capped, sizeof res);
    return res;
}

static uint32_t bench_u32(size_t val) {
    uint32_t res = 0;
    size_t capped = val <= UINT32_MAX ? val : UINT32_MAX;
    memcpy(&res, &capped, sizeof res);
    return res;
}

static unsigned char *fake_reserve(ev_out *evout, uint16_t kind, uint32_t len) {
    (void)evout;
    if (slot_open || out_count >= GBP_BENCH_OUTS || len > GBP_BENCH_REC_MAX) return NULL;
    slot_open = true;
    pending_kind = kind;
    pending_len = len;
    memset(out_bufs[out_count], 0, len);
    return out_bufs[out_count];
}

static void fake_commit(ev_out *evout) {
    (void)evout;
    if (!slot_open || out_count >= GBP_BENCH_OUTS) return;
    slot_open = false;
    out_heads[out_count] = (ev_head){.kind = pending_kind, .len = pending_len, .seq = next_seq};
    next_seq += 1u;
    out_count += 1u;
}

static void *fake_scratch(ev_out *evout, uint32_t *bytes) {
    (void)evout;
    *bytes = small_scratch ? 1u : bench_u32(sizeof bench_scratch);
    return &bench_scratch;
}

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

static void seed_route_ids(bool with_ids) {
    posting_content_route_ids *ids = &bench_pc_state.places.channel_route_ids[GBP_CHANNEL_SLOT - 1u];
    size_t acct_len = strlen(gbp_fx_account);
    size_t loc_len = strlen(gbp_fx_location);
    if (!with_ids) return;
    ids->present = 1u;
    ids->count = 2u;
    ids->channel = GBP_CHANNEL_SLOT;
    ids->items[0].kind = EDITORIAL_ROUTE_ID_ACCOUNT;
    ids->items[0].len = bench_u8(acct_len);
    memcpy(ids->items[0].value, gbp_fx_account, acct_len);
    ids->items[1].kind = EDITORIAL_ROUTE_ID_LOCATION;
    ids->items[1].len = bench_u8(loc_len);
    memcpy(ids->items[1].value, gbp_fx_location, loc_len);
}

static void seed_event(const gbp_post_input *input) {
    posting_content_event *item = &bench_pc_state.events[0];
    size_t title_len = input->title.len <= CALENDAR_TEXT_MAX ? input->title.len : CALENDAR_TEXT_MAX;
    item->used = 1u;
    item->event_id[0] = 0x11u;
    if (title_len > 0) {
        item->has_name = 1u;
        item->name_len = bench_u8(title_len);
        memcpy(item->name, input->title.ptr, title_len);
    }
    if (input->has_local_time != 0) {
        item->has_core = 1u;
        item->start_utc = input->start_utc;
        item->end_utc = input->end_utc;
        bench_pc_state.has_zone = 1u;
        bench_pc_state.zone.std_offset_s = input->start_offset_s;
        bench_pc_state.zone.dst_offset_s = input->end_offset_s;
    }
}

static void seed_pub(void) {
    posting_content_pub *pub = &bench_pc_state.pubs[0];
    pub->used = 1u;
    memcpy(pub->pub_id, bench_pub_id, CHANNELS_ID_BYTES);
    pub->post_id[0] = 0xBBu;
    pub->revision = 1u;
    pub->channel = GBP_CHANNEL_SLOT;
    pub->order = 1000u;
}

static void seed_message(void) {
    posting_content_pub *pub = &bench_pc_state.pubs[1];
    pub->used = 1u;
    pub->pub_id[0] = 0xCCu;
    pub->post_id[0] = 0xBBu;
    pub->revision = 1u;
    pub->channel = GBP_CHANNEL_SLOT;
    pub->order = 1000u;
    pub->remote_id_bytes = 5u;
    memcpy(pub->remote_id, "live1", 5);
}

void gbp_bench_place_id(uint8_t kind, const char *value) {
    posting_content_route_ids *ids = &bench_pc_state.places.channel_route_ids[GBP_CHANNEL_SLOT - 1u];
    size_t len = strlen(value);
    if (len > POSTING_CONTENT_ROUTE_ID_BYTES) return;
    for (uint32_t index = 0; index < ids->count; index++) {
        if (ids->items[index].kind != kind) continue;
        ids->items[index].len = bench_u8(len);
        memcpy(ids->items[index].value, value, len);
    }
}

void gbp_bench_move_place(void) {
    for (uint32_t slot = 0; slot < 2u; slot++) bench_pc_state.pubs[slot].sent.place.items[0].value[0] = 'z';
}

static void seed_sent_place(bool is_approved_held) {
    const posting_content_post *post = &bench_pc_state.posts[0];
    if (is_approved_held) (void)posting_content_kit_approve_held(&bench_pc_state, post->post_id);
    else (void)posting_content_kit_rule(&bench_pc_state, GBP_CHANNEL_SLOT, post->lang);
    posting_content_kit_sent_here(&bench_pc_state);
}

void gbp_bench_seed(const gbp_post_input *input, bool with_ids, bool approved) {
    posting_content_post *post = &bench_pc_state.posts[0];
    size_t sum_len = input->summary.len <= EDITORIAL_TEXT_MAX ? input->summary.len : EDITORIAL_TEXT_MAX;
    memset(&bench_pc_state, 0, sizeof bench_pc_state);
    post->used = 1u;
    post->post_id[0] = 0xBBu;
    post->event_id[0] = 0x11u;
    post->revision = 1u;
    post->channel = GBP_CHANNEL_SLOT;
    memcpy(post->lang, "en", 2);
    post->state = approved ? EDITORIAL_POST_APPROVED_STATE : EDITORIAL_POST_DRAFT;
    post->has_approval = approved ? 1u : 0u;
    post->text_bytes = bench_u16(sum_len);
    if (sum_len > 0) memcpy(post->text, input->summary.ptr, sum_len);
    seed_pub();
    seed_message();
    seed_event(input);
    seed_route_ids(with_ids);
    seed_sent_place(input->has_local_time != 0);
}

void gbp_bench_known(const char *remote_id) {
    posting_content_pub *pub = &bench_pc_state.pubs[0];
    size_t length = strlen(remote_id);
    if (length > sizeof pub->remote_id) return;
    memcpy(&pub->remote_id_bytes, &length, sizeof pub->remote_id_bytes);
    memcpy(pub->remote_id, remote_id, length);
}

void gbp_bench_fill_pub(outcall_go *outgoing) {
    channels_call_arg arg;
    memcpy(&arg, outgoing->arg, sizeof arg);
    memcpy(arg.pub_id, bench_pub_id, CHANNELS_ID_BYTES);
    arg.revision = 1u;
    arg.channel = GBP_CHANNEL_SLOT;
    memcpy(outgoing->arg, &arg, sizeof arg);
}

void gbp_bench_pictures(uint8_t count, const char *url) {
    static const char base[] = "https://media.example.test/";
    posting_content_post *post = &bench_pc_state.posts[0];
    posting_content_event *item = &bench_pc_state.events[0];
    size_t url_len = strlen(url);
    if (url_len > CALENDAR_IMAGE_URL_MAX) return;
    post->image_count = count;
    memcpy(post->images, "poster", 6);
    memcpy(post->images + EDITORIAL_IMAGE_NAME_BYTES, "poster", 6);
    item->has_images = 1u;
    item->images_count = 1u;
    item->images[0] = (posting_pictures_image){.var_len = 6u, .url_len = bench_u16(url_len), .variant = "poster"};
    memcpy(item->images[0].url, url, url_len);
    bench_pc_state.has_image_base = 1u;
    bench_pc_state.image_base_bytes = sizeof base - 1u;
    memcpy(bench_pc_state.image_base, base, sizeof base - 1u);
    (void)posting_content_kit_approve_held(&bench_pc_state, post->post_id);
}

void gbp_bench_bare(void) {
    posting_content_channel *channel = &bench_pc_state.channels[GBP_CHANNEL_SLOT - 1u];
    channel->has_desc = 1u;
    channel->desc.channel = GBP_CHANNEL_SLOT;
    channel->desc.service = POSTING_CONTENT_SERVICE_WITH_EVENT;
    bench_pc_state.places.forms[0] = (posting_route_form){.route_id = 1u, .channel = GBP_CHANNEL_SLOT, .enabled = 1u};
    (void)posting_content_kit_approve_held(&bench_pc_state, bench_pc_state.posts[0].post_id);
}

void gbp_bench_written(void) {
    posting_content_post *post = &bench_pc_state.posts[0];
    posting_approval_mark_no_event(post->event_id);
    (void)posting_content_kit_approve_held(&bench_pc_state, post->post_id);
}

void gbp_bench_link(const char *base, const char *slug) {
    posting_content_route_ids *ids = &bench_pc_state.places.channel_route_ids[GBP_CHANNEL_SLOT - 1u];
    posting_content_event *item = &bench_pc_state.events[0];
    size_t base_len = strlen(base);
    size_t slug_len = strlen(slug);
    if (base_len > POSTING_CONTENT_ROUTE_ID_BYTES || slug_len > POSTING_CONTENT_SLUG_BYTES || ids->count >= 4u) return;
    item->slug_len = bench_u8(slug_len);
    memcpy(item->slug, slug, slug_len);
    if (base_len == 0) return;
    ids->present = 1u;
    ids->items[ids->count].kind = EDITORIAL_ROUTE_ID_OTHER;
    ids->items[ids->count].len = bench_u8(base_len);
    memcpy(ids->items[ids->count].value, base, base_len);
    ids->count = bench_u8((size_t)ids->count + 1u);
    (void)posting_content_kit_approve_held(&bench_pc_state, bench_pc_state.posts[0].post_id);
}

void gbp_bench_set_now_us(int64_t now_us) {
    bench_now_us = now_us;
}

bool gbp_bench_open(void) {
    evwire_report report;
    evplan_args args = {.application = &bench_app, .mode = EVWIRE_BENCH,
                        .tables = {bench_kinds, GBP_BENCH_KINDS, bench_refs, GBP_BENCH_REFS,
                                   bench_plan_insts, GBP_BENCH_INSTANCES}};
    memset(&bench_state, 0, sizeof bench_state);
    memset(&bench_pc_state, 0, sizeof bench_pc_state);
    out_count = 0;
    slot_open = false;
    next_seq = 1u;
    last_go_seq = 0;
    bench_now_us = 1000000;
    small_scratch = false;
    if (!opened) opened = evplan_build(&bench_plan, &args, &report) == EVPLAN_OK;
    return opened;
}

void gbp_bench_set_small_scratch(bool enabled) {
    small_scratch = enabled;
}

evtest_rc gbp_bench_step_go(const outcall_go *outgoing) {
    ev_view_read reads[3] = {{&bench_pc_state, bench_u32(sizeof bench_pc_state), 0},
                             {&bench_state, bench_u32(sizeof bench_state), 0},
                             {&bench_sends_state, bench_u32(sizeof bench_sends_state), 0}};
    ev_view evview = {.reads = reads, .read_count = 3};
    ev_head head = {.kind = CHANNELS_OUTCALL_GO, .len = sizeof *outgoing, .seq = next_seq++, .time_us = bench_now_us};
    ev_out evout = {fake_reserve, fake_commit, fake_scratch, NULL};
    out_count = 0;
    slot_open = false;
    last_go_seq = head.seq;
    gbp_module.handlers[0].handle(&evview, &head, (const unsigned char *)outgoing, &evout);
    return EVTEST_OK;
}

uint32_t gbp_bench_outputs(void) {
    return out_count;
}

bool gbp_bench_output(uint32_t index, ev_head *head, const unsigned char **payload) {
    if (index >= out_count) return false;
    *head = out_heads[index];
    *payload = out_bufs[index];
    return true;
}

bool gbp_bench_is_refused_code(uint64_t go_seq, uint32_t code) {
    ev_head head;
    const unsigned char *payload = NULL;
    outcall_result result;
    channels_done_arg done;
    if (gbp_bench_outputs() != 1 || !gbp_bench_output(0, &head, &payload)) return false;
    if (head.kind != CHANNELS_OUTCALL_RESULT || head.len != sizeof result) return false;
    memcpy(&result, payload, sizeof result);
    memcpy(&done, result.done_arg, sizeof done);
    return result.go_seq == go_seq && result.outcome == OUTCALL_OUTCOME_REFUSED && result.exchanged == 0 &&
           result.http_status == 0 && done.flags == CHANNELS_DONE_FLAG_NOT_SENT && done.error_code == code;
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
