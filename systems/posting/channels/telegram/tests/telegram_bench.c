#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/rt/evplan/evplan.h"
#include "systems/posting/channels/telegram/src/telegram_glue.h"
#include "systems/posting/channels/telegram/telegram_parse.h"
#include "rt/require.h"
#include "lib/sim/testfit/testfit.h"
#include "systems/posting/channels/telegram/tests/telegram_bench.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/foreign/posting_foreign.h"
#include "systems/posting/shared/posting_content/tests/posting_content_kit.h"

enum {
    TG_BENCH_STEP_BYTES = 131072,
    TG_BENCH_MICROS = 1000000,
    TG_BENCH_KINDS = 256,
    TG_BENCH_REFS = 256,
    TG_BENCH_INSTANCES = 8,
    TG_BENCH_RECORDS = 16,
    TG_BENCH_REC_MAX = 20480,
    TG_BENCH_ORDER = 1000
};

static unsigned char tg_out_bufs[TG_BENCH_RECORDS][TG_BENCH_REC_MAX];
static telegram_scratch tg_scratch;
static telegram_state tg_state;
static posting_content_state tg_pc_state;
static posting_content_view tg_def_view;
static char tg_def_text[EDITORIAL_TEXT_MAX];
static evplan tg_plan;
static evplan_kind tg_kinds[TG_BENCH_KINDS];
static evplan_ref tg_refs[TG_BENCH_REFS];
static evplan_instance tg_plan_insts[TG_BENCH_INSTANCES];
static ev_head tg_out_heads[TG_BENCH_RECORDS];
static const unsigned char *tg_out_payloads[TG_BENCH_RECORDS];
static uint32_t tg_out_count;
static uint32_t tg_res_len;
static uint16_t tg_res_kind;
static uint64_t tg_cur_cause;
static uint64_t tg_next_seq = 1u;
static bool tg_opened;

static const ev_instance tg_instances[] = {
    {.module = &telegram_module, .state = &tg_state, .state_bytes = sizeof tg_state},
};

static const ev_instance tg_shared[] = {
    {.module = &posting_content_module, .state = &tg_pc_state, .state_bytes = sizeof tg_pc_state},
};

static const ev_subsystem tg_subsystems[] = {
    {.name = "editorial", .catalog = &editorial_catalog, .instances = NULL, .instance_count = 0},
    {.name = "channels", .catalog = &channels_catalog, .instances = tg_instances, .instance_count = 1},
};

static const ev_kind_ref tg_inputs[] = {
    {.kind = CHANNELS_OUTCALL_GO, .entry = &outcall_go_entry},
    {.kind = CHANNELS_OUTCALL_ANSWERED, .entry = &outcall_answered_entry},
};

static const ev_system tg_system = {
    .name = "posting", .subsystems = tg_subsystems, .subsystem_count = 2,
    .foreign = &posting_foreign, .shared = tg_shared, .shared_count = 1,
    .inputs = tg_inputs, .input_count = 2, .step_bytes = TG_BENCH_STEP_BYTES,
};

static const ev_system *const tg_systems[] = {&tg_system};
static const ev_application tg_app = {.name = "tg_bench", .systems = tg_systems, .system_count = 1};

static bool open_tg_plan(void) {
    evwire_report report;
    evplan_args args = {.application = &tg_app, .mode = EVWIRE_BENCH,
                        .tables = {tg_kinds, TG_BENCH_KINDS, tg_refs, TG_BENCH_REFS,
                                   tg_plan_insts, TG_BENCH_INSTANCES}};
    return evplan_build(&tg_plan, &args, &report) == EVPLAN_OK;
}

static void seed_photo_event(posting_content_state *content_state, const posting_content_view *view) {
    static const char base[] = "https://media.example.test/";
    static const char variant[] = "poster";
    posting_content_post *post = &content_state->posts[0];
    posting_content_event *item = &content_state->events[0];
    post->image_count = 1u;
    post->event_id[0] = 0x11u;
    memcpy(post->images, variant, 6u);
    content_state->has_image_base = 1u;
    content_state->image_base_bytes = 27u;
    memcpy(content_state->image_base, base, 27u);
    item->used = 1u;
    item->has_images = 1u;
    item->images_count = 1u;
    item->event_id[0] = 0x11u;
    item->images[0].var_len = 6u;
    item->images[0].url_len = view->images[0].url_len;
    memcpy(item->images[0].variant, variant, 6u);
    memcpy(item->images[0].url, view->images[0].url, view->images[0].url_len);
}

static void seed_pub_slot(posting_content_state *content_state, const posting_content_view *content) {
    static const char number[] = "-1009998887776:42";
    posting_content_pub *pub = &content_state->pubs[0];
    pub->used = 1u;
    memcpy(pub->pub_id, content->pub_id, EDITORIAL_ID_BYTES);
    pub->post_id[0] = 0xBBu;
    pub->revision = content->revision;
    pub->channel = content->channel;
    pub->order = TG_BENCH_ORDER;
    pub->remote_id_bytes = sizeof number - 1u;
    memcpy(pub->remote_id, number, sizeof number - 1u);
    if (content->channel >= 1 && content->channel <= POSTING_CONTENT_CHANNELS_CAP) {
        content_state->places.channel_route_ids[content->channel - 1u] = content->route_ids;
        content_state->places.channel_account[content->channel - 1u] = content->account;
    }
}

void tg_bench_set_content(const posting_content_view *content) {
    posting_content_post *post = &tg_pc_state.posts[0];
    uint16_t text_len = content->text.len <= EDITORIAL_TEXT_MAX ? content->text.len & UINT16_MAX : 0u;
    memset(&tg_pc_state, 0, sizeof tg_pc_state);
    post->used = 1u;
    post->post_id[0] = 0xBBu;
    post->revision = content->revision;
    post->channel = content->channel;
    memcpy(post->lang, "en", 2);
    post->state = content->approved != 0 ? EDITORIAL_POST_APPROVED_STATE : EDITORIAL_POST_DRAFT;
    post->has_approval = content->approved;
    post->text_bytes = text_len;
    if (text_len > 0) memcpy(post->text, content->text.ptr, text_len);
    if (content->image_count > 0 && content->images[0].has_url != 0) seed_photo_event(&tg_pc_state, content);
    seed_pub_slot(&tg_pc_state, content);
    rigor_require(posting_content_kit_approve_held(&tg_pc_state, post->post_id));
}

bool tg_bench_open(void) {
    if (!tg_opened) tg_opened = open_tg_plan();
    if (!tg_opened) return false;
    evplan_clear_states(&tg_plan, 0);
    tg_next_seq = 1u;
    tg_out_count = 0;
    tg_bench_default_content(&tg_def_view, tg_def_text);
    tg_bench_set_content(&tg_def_view);
    return true;
}

static unsigned char *tg_reserve_fn(ev_out *evout, uint16_t kind, uint32_t len) {
    (void)evout;
    if (tg_out_count >= TG_BENCH_RECORDS || len > TG_BENCH_REC_MAX) return NULL;
    tg_res_kind = kind;
    tg_res_len = len;
    memset(tg_out_bufs[tg_out_count], 0, len);
    return tg_out_bufs[tg_out_count];
}

static void tg_commit_fn(ev_out *evout) {
    (void)evout;
    tg_out_heads[tg_out_count] = (ev_head){.len = tg_res_len, .kind = tg_res_kind, .seq = tg_next_seq,
                                           .cause = tg_cur_cause,
                                           .time_us = (int64_t)TG_BENCH_BASE_TIME_S * TG_BENCH_MICROS};
    tg_out_payloads[tg_out_count] = tg_out_bufs[tg_out_count];
    tg_next_seq++;
    tg_out_count++;
}

static void *tg_scratch_fn(ev_out *evout, uint32_t *bytes) {
    (void)evout;
    *bytes = sizeof tg_scratch;
    return &tg_scratch;
}

static bool fold_tg_call(const ev_head *head, const unsigned char *payload) {
    if (head->kind == CHANNELS_OUTCALL_GO && head->len >= sizeof(outcall_go)) {
        outcall_go event;
        memcpy(&event, payload, sizeof event);
        telegram_gos_on_go(&tg_state.gos, head, &event);
        return true;
    }
    if (head->kind == CHANNELS_OUTCALL_ANSWERED && head->len >= sizeof(outcall_answered)) {
        outcall_answered event;
        memcpy(&event, payload, sizeof event);
        telegram_gos_on_answered(&tg_state.gos, head, &event);
        return true;
    }
    return false;
}

static bool fold_tg_out(const ev_head *head, const unsigned char *payload) {
    if (head->kind == CHANNELS_OUTCALL_RESULT && head->len >= sizeof(outcall_result)) {
        outcall_result event;
        memcpy(&event, payload, sizeof event);
        telegram_gos_on_result(&tg_state.gos, head, &event);
        return true;
    }
    if (head->kind == CHANNELS_OUTCALL_DONE && head->len >= sizeof(outcall_done)) {
        outcall_done event;
        memcpy(&event, payload, sizeof event);
        telegram_gos_on_done(&tg_state.gos, head, &event);
        return true;
    }
    return false;
}

static void fold_tg_event(const ev_head *head, const unsigned char *payload) {
    if (fold_tg_call(head, payload) || fold_tg_out(head, payload)) return;
    if (head->kind == EV_KIND_STARTED && head->len >= sizeof(ev_started)) {
        ev_started event;
        memcpy(&event, payload, sizeof event);
        telegram_gos_on_started(&tg_state.gos, head, &event);
    }
}

static void step_tg_handle(const ev_view *evview, const ev_head *head, const unsigned char *payload, ev_out *evout) {
    if (head->kind == CHANNELS_OUTCALL_GO && head->len >= sizeof(outcall_go)) {
        outcall_go event;
        memcpy(&event, payload, sizeof event);
        telegram_on_go(evview, head, &event, evout);
    } else if (head->kind == CHANNELS_OUTCALL_ANSWERED && head->len >= sizeof(outcall_answered)) {
        outcall_answered event;
        memcpy(&event, payload, sizeof event);
        telegram_on_answered(evview, head, &event, evout);
    }
}

static const ev_out_ops tg_out_ops = {.reserve = tg_reserve_fn, .commit = tg_commit_fn, .scratch = tg_scratch_fn};

static bool step_tg(uint16_t kind, const unsigned char *payload, uint32_t len, uint32_t tail_bytes) {
    ev_head head = {.len = len, .kind = kind, .seq = tg_next_seq, .cause = tg_next_seq,
                    .time_us = (int64_t)TG_BENCH_BASE_TIME_S * TG_BENCH_MICROS};
    ev_view_read reads[2] = {{&tg_pc_state, sizeof tg_pc_state, 0}, {&tg_state.gos, sizeof tg_state.gos, 0}};
    ev_view evview = {.reads = reads, .read_count = 2,
                      .tail = tail_bytes > 0 ? payload + (len - tail_bytes) : NULL, .tail_bytes = tail_bytes};
    ev_out evout = {.ops = &tg_out_ops};
    if (!tg_opened) return false;
    tg_next_seq++;
    tg_cur_cause = head.seq;
    tg_out_count = 0;
    step_tg_handle(&evview, &head, payload, &evout);
    fold_tg_event(&head, payload);
    for (uint32_t idx = 0; idx < tg_out_count; idx++) fold_tg_event(&tg_out_heads[idx], tg_out_payloads[idx]);
    return true;
}

void tg_bench_set_chat(posting_content_view *view, const char *chat_id) {
    size_t len = strlen(chat_id);
    if (len > POSTING_CONTENT_ROUTE_ID_BYTES) len = POSTING_CONTENT_ROUTE_ID_BYTES;
    memset(&view->route_ids, 0, sizeof view->route_ids);
    view->route_ids.present = 1u;
    view->route_ids.count = 1u;
    view->route_ids.channel = view->channel;
    view->route_ids.items[0].kind = EDITORIAL_ROUTE_ID_CHAT;
    view->route_ids.items[0].len = testfit_u8(len);
    if (len > 0) memcpy(view->route_ids.items[0].value, chat_id, len);
}

void tg_bench_set_photo(posting_content_view *view, const char *url) {
    size_t len = strlen(url);
    if (len > CALENDAR_IMAGE_URL_MAX) len = CALENDAR_IMAGE_URL_MAX;
    view->image_count = 1u;
    view->images[0].has_url = 1u;
    view->images[0].url_len = testfit_u16(len);
    if (len > 0) memcpy(view->images[0].url, url, len);
}

void tg_bench_default_content(posting_content_view *out, char *text_buf) {
    const char text[] = "Evening concert at 20:00";
    memset(out, 0, sizeof *out);
    out->pub_id[0] = 0xAAu;
    out->pub_id[15] = 0x55u;
    out->revision = 1u;
    out->channel = CHANNELS_SLOT_BOT;
    out->account = EDITORIAL_ACCOUNT_LIVE;
    out->approved = 1u;
    out->approved_edit = 1u;
    memcpy(out->lang, "en", 2);
    tg_bench_set_chat(out, tg_fx_chat_id);
    memcpy(text_buf, text, sizeof text - 1u);
    out->text = (core_str_t){text_buf, sizeof text - 1u};
}

static void fill_ref(channels_call_arg *arg, const char *ref_text) {
    size_t len;
    if (ref_text == NULL) return;
    len = strlen(ref_text);
    if (len > CHANNELS_CALL_REF_MAX) len = CHANNELS_CALL_REF_MAX;
    arg->ref_bytes = testfit_u8(len);
    if (len > 0) memcpy(arg->ref, ref_text, len);
}

outcall_go tg_bench_make_go(uint16_t operation, const char *ref_text) {
    outcall_go event = {.starts = 1u, .call = 1u, .service = CHANNELS_SERVICE_BOT,
                        .operation = operation, .budget_ms = 10000u, .attempt = 1u};
    channels_call_arg arg;
    memset(&arg, 0, sizeof arg);
    arg.pub_id[0] = 0xAAu;
    arg.pub_id[15] = 0x55u;
    arg.revision = 1u;
    arg.attempt = 1u;
    arg.channel = CHANNELS_SLOT_BOT;
    arg.step = CHANNELS_STEP_SINGLE;
    fill_ref(&arg, ref_text);
    memcpy(event.arg, &arg, sizeof arg);
    return event;
}

bool tg_bench_send_go(const outcall_go *event) {
    unsigned char buf[sizeof *event];
    memcpy(buf, event, sizeof *event);
    return step_tg(CHANNELS_OUTCALL_GO, buf, sizeof *event, 0u);
}

bool tg_bench_send_answered(const outcall_answered *event, core_str_t body) {
    static unsigned char buf[sizeof *event + OUTCALL_ANSWERED_TAIL_MAX];
    size_t total = sizeof *event + body.len;
    if (body.len > OUTCALL_ANSWERED_TAIL_MAX || total > UINT32_MAX) return false;
    memcpy(buf, event, sizeof *event);
    if (body.len > 0) memcpy(buf + sizeof *event, body.ptr, body.len);
    return step_tg(CHANNELS_OUTCALL_ANSWERED, buf, total & UINT32_MAX, body.len & UINT32_MAX);
}

bool tg_bench_start(uint64_t starts) {
    ev_started started = {.starts = starts};
    unsigned char buf[sizeof started];
    memcpy(buf, &started, sizeof started);
    return step_tg(EV_KIND_STARTED, buf, sizeof started, 0u);
}

uint32_t tg_bench_outputs(void) {
    return tg_out_count;
}

bool tg_bench_output(uint32_t index, ev_head *head, const unsigned char **payload) {
    if (index >= tg_out_count) return false;
    *head = tg_out_heads[index];
    *payload = tg_out_payloads[index];
    return true;
}

static core_str_t take_slice(const unsigned char *tail, size_t *offset, size_t len) {
    core_str_t slice = {.ptr = (const char *)(tail + *offset), .len = len};
    *offset += len;
    return slice;
}

bool tg_bench_parts_of(const outcall_request *fixed, const unsigned char *tail, uint32_t tail_len,
                       tg_req_parts *parts) {
    size_t offset = 0;
    size_t sum = (size_t)fixed->method_bytes + fixed->host_bytes + fixed->path_bytes + fixed->type_bytes +
                 fixed->auth_bytes + fixed->capture_bytes + fixed->body_bytes;
    if (sum != tail_len) return false;
    parts->method = take_slice(tail, &offset, fixed->method_bytes);
    parts->host = take_slice(tail, &offset, fixed->host_bytes);
    parts->path = take_slice(tail, &offset, fixed->path_bytes);
    parts->content_type = take_slice(tail, &offset, fixed->type_bytes);
    parts->auth = take_slice(tail, &offset, fixed->auth_bytes);
    parts->capture = take_slice(tail, &offset, fixed->capture_bytes);
    parts->body = take_slice(tail, &offset, fixed->body_bytes);
    return true;
}

static core_str_t lookup_token(const void *context, core_str_t name, bool taken) {
    const char *token_value = context;
    if (taken || token_value == NULL) return (core_str_t){NULL, 0};
    if (core_str_eq(name, core_str_from_cstr("TELEGRAM_BOT_TOKEN"))) return core_str_from_cstr(token_value);
    return (core_str_t){NULL, 0};
}

cred_rc tg_bench_fill(core_str_t template_bytes, const tg_fill_cfg *cfg, core_str_t *out) {
    static cred_filled filled;
    cred_source source = {.lookup = lookup_token, .context = cfg->token_value};
    core_buf_t buf;
    cred_rc result_code;
    memset(&filled, 0, sizeof filled);
    *out = (core_str_t){NULL, 0};
    if (!core_buf_init(&buf, cfg->room, cfg->room_cap)) return CRED_MALFORMED;
    filled.out = &buf;
    filled.most = cfg->most;
    result_code = cred_fill(template_bytes, &source, &filled);
    if (result_code == CRED_OK) *out = core_buf_str(&buf);
    return result_code;
}

bool tg_bench_str_is(core_str_t slice, const char *expected) {
    size_t len = strlen(expected);
    return slice.len == len && (len == 0 || memcmp(slice.ptr, expected, len) == 0);
}

bool tg_bench_contains(const void *haystack, size_t haystack_len, const char *needle) {
    size_t len = strlen(needle);
    const unsigned char *base = haystack;
    if (len == 0 || haystack_len < len) return false;
    for (size_t pos = 0; pos + len <= haystack_len; pos++) {
        if (memcmp(base + pos, needle, len) == 0) return true;
    }
    return false;
}

outcall_answered tg_bench_make_answered(uint64_t go_seq, uint16_t status, uint8_t outcome, uint8_t exchanged) {
    outcall_answered event;
    memset(&event, 0, sizeof event);
    event.go_seq = go_seq;
    event.status = status;
    event.outcome = outcome;
    event.exchanged = exchanged;
    return event;
}

telegram_ref tg_bench_ref(const char *text) {
    telegram_ref ref;
    memset(&ref, 0, sizeof ref);
    if (text != NULL) {
        size_t len = strlen(text);
        if (len > CHANNELS_CALL_REF_MAX) len = CHANNELS_CALL_REF_MAX;
        ref.bytes = testfit_u8(len);
        if (len > 0) memcpy(ref.value, text, len);
    }
    return ref;
}
