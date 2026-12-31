#include "systems/posting/channels/facebook/src/facebook_glue.h"
#include "systems/posting/channels/facebook/tests/facebook_bench.h"

#include <string.h>

#include "rt/require.h"
#include "lib/rt/evplan/evplan.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/foreign/posting_foreign.h"
#include "systems/posting/channels/chan_sends/tests/chan_sends_kit.h"
#include "systems/posting/shared/posting_content/tests/posting_content_kit.h"

enum {
    BENCH_STEP_BYTES = 131072,
    BENCH_MICROS = 1000000,
    FILL_CAP = CRED_BODY_MAX + 64,
    BENCH_KINDS = 256,
    BENCH_REFS = 512,
    BENCH_INSTANCES = 8,
    BENCH_RECORDS = 16,
    BENCH_REC_MAX = 20480
};

static unsigned char bench_out_bufs[BENCH_RECORDS][BENCH_REC_MAX];
static ev_head bench_out_heads[BENCH_RECORDS];
static const unsigned char *bench_out_payloads[BENCH_RECORDS];
static uint32_t bench_out_used;
static uint32_t bench_res_len;
static uint16_t bench_res_kind;
static uint64_t bench_cur_cause;
static uint64_t bench_next_seq = 1u;
static facebook_scratch bench_scratch;
static facebook_state bench_state;
static posting_content_state bench_pc_state;
static chan_sends_state bench_sends_state;
static evplan bench_plan;
static evplan_kind bench_kinds[BENCH_KINDS];
static evplan_ref bench_refs[BENCH_REFS];
static evplan_instance bench_plan_insts[BENCH_INSTANCES];
static bool bench_opened;
static char fill_path_room[CRED_PATH_MAX + 64];
static char fill_auth_room[CRED_AUTHORIZATION_MAX + 64];
static char fill_body_room[FILL_CAP];
static core_buf_t fill_path_buf;
static core_buf_t fill_auth_buf;
static core_buf_t fill_body_buf;

static const ev_instance bench_instances[] = {
    {.module = &facebook_module, .state = &bench_state, .state_bytes = sizeof bench_state},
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
    {.kind = CHANNELS_OUTCALL_DONE, .entry = &outcall_done_entry},
};

static const ev_system bench_system = {
    .name = "posting", .subsystems = bench_subsystems, .subsystem_count = 2,
    .foreign = &posting_foreign, .shared = bench_shared, .shared_count = 1,
    .inputs = bench_inputs, .input_count = 3, .step_bytes = BENCH_STEP_BYTES,
};

static const ev_system *const bench_systems[] = {&bench_system};
static const ev_application bench_app = {.name = "fb_bench", .systems = bench_systems, .system_count = 1};

static core_str_t fake_lookup(const void *context, core_str_t name, bool taken) {
    (void)context;
    if (taken) return (core_str_t){NULL, 0};
    if (bench_str_is(name, FACEBOOK_SECRET_PAGE_TOKEN)) return core_str_from_cstr(FX_TOKEN);
    return (core_str_t){NULL, 0};
}

static core_str_t fake_identity(const void *context, core_str_t name) {
    (void)context;
    if (bench_str_is(name, FACEBOOK_IDENTITY_PAGE_ID)) return core_str_from_cstr(FX_PAGE_ID);
    return (core_str_t){NULL, 0};
}

static bool open_plan_once(void) {
    evwire_report report;
    evplan_args args = {.application = &bench_app, .mode = EVWIRE_BENCH,
                        .tables = {bench_kinds, BENCH_KINDS, bench_refs, BENCH_REFS,
                                   bench_plan_insts, BENCH_INSTANCES}};
    return evplan_build(&bench_plan, &args, &report) == EVPLAN_OK;
}

bool facebook_bench_open(void) {
    if (!bench_opened) bench_opened = open_plan_once();
    if (!bench_opened) return false;
    evplan_clear_states(&bench_plan, 0);
    bench_next_seq = 1u;
    bench_out_used = 0;
    return true;
}

static void fb_seed_pub(const posting_content_view *item) {
    posting_content_pub *pub = &bench_pc_state.pubs[0];
    pub->used = 1u;
    memcpy(pub->pub_id, item->pub_id, EDITORIAL_ID_BYTES);
    pub->post_id[0] = 0xBBu;
    pub->revision = item->revision;
    pub->channel = item->channel;
    pub->order = 1000u;
    bench_pc_state.pubs[1] = *pub;
    bench_pc_state.pubs[1].pub_id[0] = 0xCCu;
    bench_pc_state.pubs[1].remote_id_bytes = 2u;
    memcpy(bench_pc_state.pubs[1].remote_id, "42", 2);
    bench_pc_state.places.channel_route_ids[FACEBOOK_CHANNEL_SLOT - 1u] = item->route_ids;
}

static void fb_copy_one_image(const posting_content_view *item, posting_content_post *post,
                              posting_content_event *event_row, uint8_t idx) {
    const posting_content_image *src = &item->images[idx];
    posting_pictures_image *dst = &event_row->images[idx];
    memcpy(post->images + (size_t)idx * EDITORIAL_IMAGE_NAME_BYTES, src->variant, src->variant_len);
    dst->order = idx;
    dst->var_len = src->variant_len;
    dst->url_len = src->url_len;
    memcpy(dst->variant, src->variant, src->variant_len);
    if (src->url_len > 0) memcpy(dst->url, src->url, src->url_len);
}

static void fb_seed_images(const posting_content_view *item, posting_content_post *post) {
    posting_content_event *event_row = &bench_pc_state.events[0];
    static const char base[] = "https://img.example.test/";
    size_t base_len = sizeof base - 1u;
    if (item->image_count == 0) return;
    bench_pc_state.has_image_base = 1u;
    memcpy(&bench_pc_state.image_base_bytes, &base_len, sizeof bench_pc_state.image_base_bytes);
    memcpy(bench_pc_state.image_base, base, base_len);
    event_row->used = 1u;
    event_row->has_images = 1u;
    event_row->event_id[0] = 0xCCu;
    event_row->images_count = item->image_count;
    post->event_id[0] = 0xCCu;
    post->image_count = item->image_count;
    for (uint8_t idx = 0; idx < item->image_count && idx < POSTING_CONTENT_IMAGES_MAX; idx++) {
        fb_copy_one_image(item, post, event_row, idx);
    }
}

void bench_set_content(const posting_content_view *item) {
    posting_content_post *post = &bench_pc_state.posts[0];
    uint16_t text_len = 0;
    memset(&bench_pc_state, 0, sizeof bench_pc_state);
    if (item->text.len <= EDITORIAL_TEXT_MAX) memcpy(&text_len, &item->text.len, sizeof text_len);
    post->used = 1u;
    post->post_id[0] = 0xBBu;
    post->revision = item->revision;
    post->channel = item->channel;
    memcpy(post->lang, "en", 2);
    post->state = item->approved != 0 ? EDITORIAL_POST_APPROVED_STATE : EDITORIAL_POST_DRAFT;
    post->has_approval = item->approved;
    post->text_bytes = text_len;
    if (text_len > 0) memcpy(post->text, item->text.ptr, text_len);
    fb_seed_images(item, post);
    fb_seed_pub(item);
    rigor_require(posting_content_kit_approve_held(&bench_pc_state, post->post_id));
}

static unsigned char *fb_reserve_fn(ev_out *evout, uint16_t kind, uint32_t len) {
    (void)evout;
    if (bench_out_used >= BENCH_RECORDS || len > BENCH_REC_MAX) return NULL;
    bench_res_kind = kind;
    bench_res_len = len;
    memset(bench_out_bufs[bench_out_used], 0, len);
    return bench_out_bufs[bench_out_used];
}

static void fb_commit_fn(ev_out *evout) {
    (void)evout;
    bench_out_heads[bench_out_used] = (ev_head){.len = bench_res_len, .kind = bench_res_kind, .seq = bench_next_seq,
                                                .cause = bench_cur_cause,
                                                .time_us = (int64_t)BENCH_TIME_S * BENCH_MICROS};
    bench_out_payloads[bench_out_used] = bench_out_bufs[bench_out_used];
    bench_next_seq++;
    bench_out_used++;
}

static void *fb_scratch_fn(ev_out *evout, uint32_t *bytes) {
    (void)evout;
    *bytes = sizeof bench_scratch;
    return &bench_scratch;
}

static void fold_fb_event(const ev_head *head, const unsigned char *payload) {
    if (head->kind == CHANNELS_OUTCALL_GO && head->len >= sizeof(outcall_go)) {
        outcall_go event;
        memcpy(&event, payload, sizeof event);
        facebook_book_on_outcall_go(&bench_state.book, head, &event);
    } else if (head->kind == CHANNELS_OUTCALL_ANSWERED && head->len >= sizeof(outcall_answered)) {
        outcall_answered event;
        memcpy(&event, payload, sizeof event);
        facebook_book_on_outcall_answered(&bench_state.book, head, &event);
    } else if (head->kind == CHANNELS_OUTCALL_DONE && head->len >= sizeof(outcall_done)) {
        outcall_done event;
        memcpy(&event, payload, sizeof event);
        facebook_book_on_outcall_done(&bench_state.book, head, &event);
    } else if (head->kind == EV_KIND_STARTED && head->len >= sizeof(ev_started)) {
        ev_started event;
        memcpy(&event, payload, sizeof event);
        facebook_book_on_started(&bench_state.book, head, &event);
    }
}

static void step_fb_handle(const ev_view *evview, const ev_head *head, const unsigned char *payload, ev_out *evout) {
    if (head->kind == CHANNELS_OUTCALL_GO && head->len >= sizeof(outcall_go)) {
        outcall_go event;
        memcpy(&event, payload, sizeof event);
        facebook_on_outcall_go(evview, head, &event, evout);
    } else if (head->kind == CHANNELS_OUTCALL_ANSWERED && head->len >= sizeof(outcall_answered)) {
        outcall_answered event;
        memcpy(&event, payload, sizeof event);
        facebook_on_outcall_answered(evview, head, &event, evout);
    }
}

static const ev_out_ops fb_out_ops = {.reserve = fb_reserve_fn, .commit = fb_commit_fn, .scratch = fb_scratch_fn};

static bool step_fb(uint16_t kind, const unsigned char *payload, uint32_t len, uint32_t tail_bytes) {
    ev_head head = {.len = len, .kind = kind, .seq = bench_next_seq, .cause = bench_next_seq,
                    .time_us = (int64_t)BENCH_TIME_S * BENCH_MICROS};
    ev_view_read reads[3] = {{&bench_pc_state, sizeof bench_pc_state, 0},
                             {&bench_state.book, sizeof bench_state.book, 0},
                             {&bench_sends_state, sizeof bench_sends_state, 0}};
    ev_view evview = {.reads = reads, .read_count = 3,
                      .tail = tail_bytes > 0 ? payload + (len - tail_bytes) : NULL, .tail_bytes = tail_bytes};
    ev_out evout = {.ops = &fb_out_ops};
    if (!bench_opened) return false;
    bench_next_seq++; bench_cur_cause = head.seq; bench_out_used = 0;
    step_fb_handle(&evview, &head, payload, &evout);
    fold_fb_event(&head, payload);
    for (uint32_t idx = 0; idx < bench_out_used; idx++) fold_fb_event(&bench_out_heads[idx], bench_out_payloads[idx]);
    return true;
}

void bench_send_started(const uint8_t *pub_id, int64_t from_utc) {
    memset(&bench_sends_state, 0, sizeof bench_sends_state);
    if (from_utc > 0) chan_sends_kit_from(&bench_sends_state, pub_id, from_utc);
}

posting_content_state *bench_content(void) {
    return &bench_pc_state;
}

bool bench_step_go(const outcall_go *event, uint64_t *seq_out) {
    unsigned char buf[sizeof *event];
    if (!bench_opened) return false;
    if (seq_out != NULL) *seq_out = bench_next_seq;
    memcpy(buf, event, sizeof *event);
    return step_fb(CHANNELS_OUTCALL_GO, buf, sizeof *event, 0u);
}

static _Alignas(8) unsigned char answer_room[OUTCALL_ANSWERED_BYTES + 1024];

bool bench_step_answered(const outcall_answered *event, core_str_t body) {
    uint32_t total = OUTCALL_ANSWERED_BYTES;
    uint32_t body_len = 0;
    if (!bench_opened || body.len > 1024) return false;
    memcpy(&body_len, &body.len, sizeof body_len);
    memcpy(answer_room, event, sizeof *event);
    if (body.len > 0) memcpy(answer_room + sizeof *event, body.ptr, body.len);
    return step_fb(CHANNELS_OUTCALL_ANSWERED, answer_room, total + body_len, body_len);
}

bool facebook_bench_start(uint64_t starts) {
    ev_started started = {.starts = starts};
    unsigned char buf[sizeof started];
    if (!bench_opened) return false;
    memcpy(buf, &started, sizeof started);
    return step_fb(EV_KIND_STARTED, buf, sizeof started, 0u);
}

uint32_t bench_out_count(void) {
    return bench_opened ? bench_out_used : 0u;
}

bool bench_out_at(uint32_t index, ev_head *head, const unsigned char **payload) {
    if (!bench_opened || index >= bench_out_used) return false;
    *head = bench_out_heads[index];
    *payload = bench_out_payloads[index];
    return true;
}

bool bench_contains(const unsigned char *hay, size_t hay_len, const char *needle) {
    size_t needle_len = strlen(needle);
    if (needle_len == 0 || needle_len > hay_len) return false;
    for (size_t offset = 0; offset <= hay_len - needle_len; offset++) {
        if (memcmp(hay + offset, needle, needle_len) == 0) return true;
    }
    return false;
}

bool bench_str_is(core_str_t got, const char *want) {
    size_t want_len = strlen(want);
    return got.len == want_len && (want_len == 0 || memcmp(got.ptr, want, want_len) == 0);
}

bool bench_fill_template(core_str_t tpl, uint32_t most, core_buf_t *sink) {
    cred_source source = {.lookup = fake_lookup, .context = NULL, .identity = fake_identity};
    cred_filled filled;
    memset(&filled, 0, sizeof filled);
    filled.out = sink;
    filled.most = most;
    return cred_fill(tpl, &source, &filled) == CRED_OK;
}

bool bench_fill_result(const facebook_request_result *built, bench_filled_request *filled) {
    memset(filled, 0, sizeof *filled);
    if (!core_buf_init(&fill_path_buf, fill_path_room, sizeof fill_path_room)) return false;
    if (!core_buf_init(&fill_auth_buf, fill_auth_room, sizeof fill_auth_room)) return false;
    if (!core_buf_init(&fill_body_buf, fill_body_room, sizeof fill_body_room)) return false;
    if (!bench_fill_template(built->path_tpl, CRED_PATH_MAX, &fill_path_buf)) return false;
    if (!bench_fill_template(built->auth_tpl, CRED_AUTHORIZATION_MAX, &fill_auth_buf)) return false;
    if (!bench_fill_template(built->body_tpl, CRED_BODY_MAX, &fill_body_buf)) return false;
    filled->method = built->method;
    filled->host = built->host;
    filled->path = core_buf_str(&fill_path_buf);
    filled->content_type = built->content_type;
    filled->auth = core_buf_str(&fill_auth_buf);
    filled->body = core_buf_str(&fill_body_buf);
    return true;
}

static bool take_slice(const unsigned char **cursor, uint32_t *left, uint32_t want, core_str_t *out) {
    if (want > *left) return false;
    *out = (core_str_t){(const char *)*cursor, want};
    *cursor += want;
    *left -= want;
    return true;
}

bool bench_fill_event(const outcall_request *fixed, const unsigned char *tail, uint32_t tail_len,
                      bench_filled_request *filled) {
    const unsigned char *cursor = tail;
    uint32_t left = tail_len;
    facebook_request_result wrap;
    core_str_t capture;
    memset(&wrap, 0, sizeof wrap);
    if (!take_slice(&cursor, &left, fixed->method_bytes, &wrap.method)) return false;
    if (!take_slice(&cursor, &left, fixed->host_bytes, &wrap.host)) return false;
    if (!take_slice(&cursor, &left, fixed->path_bytes, &wrap.path_tpl)) return false;
    if (!take_slice(&cursor, &left, fixed->type_bytes, &wrap.content_type)) return false;
    if (!take_slice(&cursor, &left, fixed->auth_bytes, &wrap.auth_tpl)) return false;
    if (!take_slice(&cursor, &left, fixed->capture_bytes, &capture)) return false;
    if (!take_slice(&cursor, &left, fixed->body_bytes, &wrap.body_tpl) || left != 0) return false;
    return bench_fill_result(&wrap, filled);
}

void bench_fill_cyrillic(char *dst, size_t char_count) {
    static const unsigned char letter[2] = {0xD0u, 0x90u};
    for (size_t index = 0; index < char_count; index++) {
        memcpy(dst + index * 2u, letter, 2);
    }
}

editorial_channel_desc bench_facebook_desc(void) {
    editorial_channel_desc desc;
    memset(&desc, 0, sizeof desc);
    desc.text_max_chars = 63206u;
    desc.caption_max_chars = 63206u;
    desc.sched_min_s = 600u;
    desc.sched_max_s = 2592000u;
    desc.flags = EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE | EDITORIAL_CHAN_CAN_SCHEDULE;
    desc.channel = 4u;
    desc.mode = EDITORIAL_MODE_API;
    desc.outcome_class = EDITORIAL_CLASS_LISTING;
    desc.service = 4u;
    desc.enabled = 1u;
    desc.image_rule = EDITORIAL_IMAGE_PUBLIC_HTTPS;
    desc.lang_count = 1u;
    desc.langs[0] = 'e';
    desc.langs[1] = 'n';
    return desc;
}
