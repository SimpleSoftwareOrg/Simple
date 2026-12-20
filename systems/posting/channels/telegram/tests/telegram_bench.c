#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "systems/posting/channels/telegram/tests/telegram_bench.h"

enum {
    TG_BENCH_AREA_BYTES = 131072,
    TG_BENCH_JOURNAL_BYTES = 1048576,
    TG_BENCH_STEP_BYTES = 131072,
    TG_BENCH_MICROS = 1000000
};

static _Alignas(8) unsigned char tg_area[TG_BENCH_AREA_BYTES];
static _Alignas(8) unsigned char tg_journal[TG_BENCH_JOURNAL_BYTES];
static telegram_scratch tg_scratch;
static telegram_state tg_state;
static telegram_state tg_initial;
static evtest_kit tg_kit;
static bool tg_opened;

static const ev_instance tg_instances[] = {
    {.module = &telegram_module, .state = &tg_state, .initial = &tg_initial, .state_bytes = sizeof tg_state},
};

static const ev_subsystem tg_subsystem = {
    .name = "channels",
    .catalog = &channels_catalog,
    .instances = tg_instances,
    .instance_count = 1,
};

static const ev_kind_ref tg_inputs[] = {
    {.kind = CHANNELS_OUTCALL_GO, .entry = &outcall_go_entry},
    {.kind = CHANNELS_OUTCALL_ANSWERED, .entry = &outcall_answered_entry},
};

static bool open_tg_kit(void) {
    evwire_report report;
    evtest_config config = {.system_name = "posting", .subsystem = &tg_subsystem, .foreign = NULL,
                            .module = "channels.telegram", .area = tg_area, .area_bytes = sizeof tg_area,
                            .scratch = &tg_scratch, .scratch_bytes = sizeof tg_scratch,
                            .system_number = TG_BENCH_SYSTEM};
    evtest_kit_config extra = {.journal = tg_journal, .journal_bytes = sizeof tg_journal,
                               .step_bytes = TG_BENCH_STEP_BYTES, .inputs = tg_inputs, .input_count = 2};
    return evtest_kit_open(&tg_kit, &config, &extra, &report) == EVTEST_OK;
}

bool tg_bench_open(void) {
    memset(&tg_initial, 0, sizeof tg_initial);
    tg_bench_default_content(&tg_initial.content);
    if (!tg_opened || evtest_kit_spoiled(&tg_kit)) tg_opened = open_tg_kit();
    if (!tg_opened) return false;
    tg_kit.journal_used = 0;
    return evtest_kit_refold(&tg_kit) == EVTEST_OK;
}

void tg_bench_set_content(const telegram_content *content) {
    tg_initial.content = *content;
    (void)evtest_kit_refold(&tg_kit);
}

void tg_bench_default_content(telegram_content *out) {
    const char text[] = "Evening concert at 20:00";
    size_t chat_len = strlen(tg_fx_chat_id);
    memset(out, 0, sizeof *out);
    out->pub_id[0] = 0xAAu;
    out->pub_id[15] = 0x55u;
    out->revision = 1u;
    out->channel = CHANNELS_SLOT_BOT;
    if (chat_len <= TELEGRAM_CHAT_ID_MAX) out->chat_id_bytes = chat_len & UINT8_MAX;
    memcpy(out->chat_id, tg_fx_chat_id, out->chat_id_bytes);
    out->text_bytes = (sizeof text - 1u) & UINT32_MAX;
    memcpy(out->text, text, out->text_bytes);
}

static void fill_ref(channels_call_arg *arg, const char *ref_text) {
    size_t len;
    if (ref_text == NULL) return;
    len = strlen(ref_text);
    if (len > CHANNELS_CALL_REF_MAX) len = CHANNELS_CALL_REF_MAX;
    arg->ref_bytes = len & UINT8_MAX;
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
    evtest_event wrapped = {.kind = CHANNELS_OUTCALL_GO, .len = sizeof *event, .payload = event,
                            .time_us = (int64_t)TG_BENCH_BASE_TIME_S * TG_BENCH_MICROS, .stored = true};
    return tg_opened && evtest_kit_step(&tg_kit, &wrapped) == EVTEST_OK;
}

bool tg_bench_send_answered(const outcall_answered *event, core_str_t body) {
    static unsigned char buf[sizeof *event + OUTCALL_ANSWERED_TAIL_MAX];
    size_t total = sizeof *event + body.len;
    evtest_event wrapped;
    if (body.len > OUTCALL_ANSWERED_TAIL_MAX || total > UINT32_MAX) return false;
    memcpy(buf, event, sizeof *event);
    if (body.len > 0) memcpy(buf + sizeof *event, body.ptr, body.len);
    wrapped = (evtest_event){.kind = CHANNELS_OUTCALL_ANSWERED, .len = total & UINT32_MAX, .payload = buf,
                             .time_us = (int64_t)TG_BENCH_BASE_TIME_S * TG_BENCH_MICROS, .stored = true};
    return tg_opened && evtest_kit_step(&tg_kit, &wrapped) == EVTEST_OK;
}

bool tg_bench_start(uint64_t starts) {
    return tg_opened && evtest_kit_start(&tg_kit, starts, (int64_t)TG_BENCH_BASE_TIME_S * TG_BENCH_MICROS) == EVTEST_OK;
}

uint32_t tg_bench_outputs(void) {
    return evtest_output_count(&tg_kit.bench);
}

bool tg_bench_output(uint32_t index, ev_head *head, const unsigned char **payload) {
    return evtest_output(&tg_kit.bench, index, head, payload);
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
        ref.bytes = len & UINT8_MAX;
        if (len > 0) memcpy(ref.value, text, len);
    }
    return ref;
}
