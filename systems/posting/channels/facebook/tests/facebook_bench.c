#include "systems/posting/channels/facebook/tests/facebook_bench.h"

#include <string.h>

enum {
    BENCH_AREA_BYTES = 131072,
    BENCH_JOURNAL_BYTES = 1048576,
    BENCH_STEP_BYTES = 131072,
    BENCH_MICROS = 1000000,
    FILL_CAP = CRED_BODY_MAX + 64
};

static _Alignas(8) unsigned char bench_area[BENCH_AREA_BYTES];
static _Alignas(8) unsigned char bench_journal[BENCH_JOURNAL_BYTES];
static facebook_scratch bench_scratch;
static facebook_state bench_state;
static evtest_kit bench_kit;
static bool bench_opened;
static char fill_path_room[CRED_PATH_MAX + 64];
static char fill_auth_room[CRED_AUTHORIZATION_MAX + 64];
static char fill_body_room[FILL_CAP];
static core_buf_t fill_path_buf;
static core_buf_t fill_auth_buf;
static core_buf_t fill_body_buf;

static const ev_instance bench_instances[] = {
    {.module = &facebook_module, .state = &bench_state, .state_bytes = sizeof bench_state},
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
    {.kind = CHANNELS_OUTCALL_DONE, .entry = &outcall_done_entry},
};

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

static bool open_kit_once(void) {
    evwire_report report;
    evtest_config config = {.system_name = "posting", .subsystem = &bench_subsystem,
                            .module = "channels.facebook", .area = bench_area, .area_bytes = sizeof bench_area,
                            .scratch = &bench_scratch, .scratch_bytes = sizeof bench_scratch,
                            .system_number = BENCH_SYSTEM};
    evtest_kit_config extra = {.journal = bench_journal, .journal_bytes = sizeof bench_journal,
                               .step_bytes = BENCH_STEP_BYTES, .inputs = bench_inputs,
                               .input_count = sizeof bench_inputs / sizeof bench_inputs[0]};
    return evtest_kit_open(&bench_kit, &config, &extra, &report) == EVTEST_OK;
}

bool bench_open(void) {
    if (!bench_opened || evtest_kit_spoiled(&bench_kit)) bench_opened = open_kit_once();
    if (!bench_opened) return false;
    bench_kit.journal_used = 0;
    return evtest_kit_refold(&bench_kit) == EVTEST_OK;
}

bool bench_step_go(const outcall_go *event, uint64_t *seq_out) {
    evtest_event item = {.kind = CHANNELS_OUTCALL_GO, .len = sizeof *event, .payload = event,
                         .time_us = (int64_t)BENCH_TIME_S * BENCH_MICROS, .stored = false};
    if (!bench_opened) return false;
    if (seq_out != NULL) *seq_out = evtest_next_seq(&bench_kit.bench);
    return evtest_kit_step(&bench_kit, &item) == EVTEST_OK;
}

static _Alignas(8) unsigned char answer_room[OUTCALL_ANSWERED_BYTES + 1024];

bool bench_step_answered(const outcall_answered *event, core_str_t body) {
    uint32_t total = OUTCALL_ANSWERED_BYTES;
    if (!bench_opened || body.len > 1024) return false;
    memcpy(answer_room, event, sizeof *event);
    if (body.len > 0) {
        size_t copy = body.len;
        memcpy(answer_room + sizeof *event, body.ptr, copy);
        for (size_t step = 0; step < copy; step++) total += 1u;
    }
    evtest_event item = {.kind = CHANNELS_OUTCALL_ANSWERED, .len = total, .payload = answer_room,
                         .time_us = (int64_t)BENCH_TIME_S * BENCH_MICROS, .stored = false};
    return evtest_kit_step(&bench_kit, &item) == EVTEST_OK;
}

bool bench_start(uint64_t starts) {
    if (!bench_opened) return false;
    return evtest_kit_start(&bench_kit, starts, (int64_t)BENCH_TIME_S * BENCH_MICROS) == EVTEST_OK;
}

uint32_t bench_out_count(void) {
    if (!bench_opened) return 0;
    return evtest_output_count(&bench_kit.bench);
}

bool bench_out_at(uint32_t index, ev_head *head, const unsigned char **payload) {
    if (!bench_opened) return false;
    return evtest_output(&bench_kit.bench, index, head, payload);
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
