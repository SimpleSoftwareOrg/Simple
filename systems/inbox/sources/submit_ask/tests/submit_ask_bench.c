#include <string.h>

#include "systems/inbox/sources/submit_ask/tests/submit_ask_bench.h"
#include "lib/view/rows/rows.h"

enum {
    SUBMIT_ASK_AREA_BYTES = 131072,
    SUBMIT_ASK_STEP_BYTES = 131072,
    SUBMIT_ASK_JOURNAL_BYTES = 4194304,
    SUBMIT_ASK_CFG_ROOM_BYTES = 1024,
    SUBMIT_ASK_CALL_ROOM_BYTES = CALL_REQUEST_BYTES + CALL_ARGS_MAX
};

static _Alignas(8) unsigned char submit_ask_area_room[SUBMIT_ASK_AREA_BYTES];
static _Alignas(8) unsigned char submit_ask_journal_room[SUBMIT_ASK_JOURNAL_BYTES];
static _Alignas(8) unsigned char submit_ask_scratch_room[sizeof(submit_ask_scratch)];
static _Alignas(8) unsigned char submit_ask_cfg_room[SUBMIT_ASK_CFG_ROOM_BYTES];
static _Alignas(8) unsigned char submit_ask_call_room[SUBMIT_ASK_CALL_ROOM_BYTES];

static submit_ask_state submit_ask_module_state;
static evtest_kit submit_ask_kit_store;

static const ev_instance submit_ask_instances[] = {
    {.module = &submit_ask_module, .state = &submit_ask_module_state,
     .state_bytes = sizeof submit_ask_module_state},
};

static const ev_subsystem submit_ask_subsystem = {
    .name = "sources", .catalog = &sources_catalog, .instances = submit_ask_instances, .instance_count = 1};

static const ev_kind_ref submit_ask_inputs[] = {
    {SOURCES_CALL_ASKED, &call_asked_entry},
};

bool submit_ask_bench_open(void) {
    evtest_config config = {.system_name = "inbox", .subsystem = &submit_ask_subsystem,
                            .module = "sources.submit_ask", .area = submit_ask_area_room,
                            .area_bytes = sizeof submit_ask_area_room, .scratch = submit_ask_scratch_room,
                            .scratch_bytes = sizeof submit_ask_scratch_room,
                            .system_number = SOURCES_SYSTEM_NUMBER};
    evtest_kit_config extra = {.journal = submit_ask_journal_room,
                               .journal_bytes = sizeof submit_ask_journal_room,
                               .step_bytes = SUBMIT_ASK_STEP_BYTES, .inputs = submit_ask_inputs,
                               .input_count = sizeof submit_ask_inputs / sizeof submit_ask_inputs[0]};
    memset(&submit_ask_module_state, 0, sizeof submit_ask_module_state);
    return evtest_kit_open(&submit_ask_kit_store, &config, &extra, NULL) == EVTEST_OK;
}

const submit_ask_book *submit_ask_bench_book(void) {
    return &submit_ask_module_state.book;
}

bool submit_ask_bench_refold(void) {
    return evtest_kit_refold(&submit_ask_kit_store) == EVTEST_OK;
}

static bool submit_ask_bench_fill_workers(sources_submit_settings *cfg, const submit_ask_bench_cfg *spec) {
    for (uint8_t index = 0; index < spec->worker_count; index++) {
        uint8_t hash[SOURCES_HASH_BYTES];
        if (!submit_ask_worker_hash(spec->workers[index], hash)) return false;
        memcpy(cfg->workers + (uint32_t)index * SOURCES_HASH_BYTES, hash, SOURCES_HASH_BYTES);
    }
    return true;
}

static bool submit_ask_bench_narrow_u8(size_t value, uint8_t *out) {
    if (value > UINT8_MAX || out == NULL) return false;
    memcpy(out, &value, sizeof *out);
    return true;
}

static bool submit_ask_bench_narrow_u32(size_t value, uint32_t *out) {
    if (value > UINT32_MAX || out == NULL) return false;
    memcpy(out, &value, sizeof *out);
    return true;
}

static bool submit_ask_bench_fill_sites(uint32_t offset, const submit_ask_bench_cfg *spec) {
    for (uint8_t index = 0; index < spec->site_count; index++) {
        sources_submit_site row;
        size_t name_len = strlen(spec->sites[index]);
        uint8_t name_u8 = 0;
        if (name_len == 0 || name_len > SOURCES_SUBMIT_SITE_NAME_MAX) return false;
        if (!submit_ask_bench_narrow_u8(name_len, &name_u8)) return false;
        memset(&row, 0, sizeof row);
        memcpy(row.name, spec->sites[index], name_len);
        row.name_bytes = name_u8;
        memcpy(submit_ask_cfg_room + offset + (uint32_t)index * sizeof row, &row, sizeof row);
    }
    return true;
}

bool submit_ask_bench_configure(const submit_ask_bench_cfg *cfg) {
    sources_submit_settings head = {.rate_per_hour = cfg->rate_per_hour,
                                    .max_text_bytes = cfg->max_text_bytes,
                                    .worker_count = cfg->worker_count, .site_count = cfg->site_count};
    uint32_t total = 0;
    uint32_t head_bytes = 0;
    if (cfg->worker_count > SOURCES_SUBMIT_WORKERS_MAX || cfg->site_count > SOURCES_SUBMIT_SITES_MAX) {
        return false;
    }
    if (!submit_ask_bench_narrow_u32(sizeof head, &head_bytes)) return false;
    total = head_bytes + (uint32_t)cfg->site_count * SOURCES_SUBMIT_SITE_BYTES;
    if (total > sizeof submit_ask_cfg_room || !submit_ask_bench_fill_workers(&head, cfg)) return false;
    memset(submit_ask_cfg_room, 0, total);
    memcpy(submit_ask_cfg_room, &head, sizeof head);
    if (!submit_ask_bench_fill_sites(head_bytes, cfg)) return false;
    return submit_ask_bench_fold_raw(SOURCES_SUBMIT_SETTINGS, submit_ask_cfg_room, total,
                                      (int64_t)SUBMIT_ASK_BENCH_BASE_TIME_S * 1000000);
}

bool submit_ask_bench_configure_default(void) {
    static const uint32_t workers[1] = {SUBMIT_ASK_BENCH_WORKER_ONE};
    static const char *const sites[2] = {"mail_alpha", "mail_beta"};
    submit_ask_bench_cfg cfg = {.workers = workers, .worker_count = 1, .sites = sites, .site_count = 2};
    return submit_ask_bench_configure(&cfg);
}

bool submit_ask_bench_fold_raw(uint16_t kind, const void *payload, uint32_t length, int64_t time_us) {
    evtest_event wrapped = {.kind = kind, .len = length, .payload = payload,
                            .time_us = time_us, .stored = true};
    return evtest_kit_fold(&submit_ask_kit_store, &wrapped) == EVTEST_OK;
}

bool submit_ask_bench_call_raw(const call_request *req, const char *tail, uint32_t tail_len, int64_t time_us) {
    evtest_event wrapped;
    uint32_t req_bytes = 0;
    if (req == NULL || tail_len > CALL_ARGS_MAX || !submit_ask_bench_narrow_u32(sizeof *req, &req_bytes)) {
        return false;
    }
    memcpy(submit_ask_call_room, req, sizeof *req);
    if (tail_len > 0 && tail != NULL) memcpy(submit_ask_call_room + sizeof *req, tail, tail_len);
    wrapped = (evtest_event){.kind = SOURCES_CALL_ASKED, .len = req_bytes + tail_len,
                             .payload = submit_ask_call_room, .time_us = time_us, .stored = false};
    return evtest_kit_step(&submit_ask_kit_store, &wrapped) == EVTEST_OK;
}

bool submit_ask_bench_send(const submit_ask_bench_call *spec) {
    uint32_t len_u32 = 0;
    size_t len = spec->args_json != NULL ? strlen(spec->args_json) : 0;
    call_request req;
    if (len > CALL_ARGS_MAX || !submit_ask_bench_narrow_u32(len, &len_u32)) return false;
    req = (call_request){.ticket = {.conn = spec->conn, .person = spec->person,
                                    .tool = spec->tool, .caller = spec->caller},
                         .starts = 1, .address = {.system = SOURCES_SYSTEM_NUMBER, .slot = SOURCES_SCOPE},
                         .args_bytes = len_u32};
    return submit_ask_bench_call_raw(&req, spec->args_json, len_u32, spec->time_us);
}

bool submit_ask_bench_submit_json(uint32_t person, int64_t now_s, const char *args_json) {
    submit_ask_bench_call spec = {.conn = 1, .person = person, .tool = SUBMIT_ASK_TOOL_SUBMIT,
                                  .caller = CALL_CALLER_READER, .time_us = now_s * 1000000,
                                  .args_json = args_json};
    return submit_ask_bench_send(&spec);
}

bool submit_ask_bench_known_json(uint32_t person, int64_t now_s, const char *args_json) {
    submit_ask_bench_call spec = {.conn = 2, .person = person, .tool = SUBMIT_ASK_TOOL_KNOWN,
                                  .caller = CALL_CALLER_READER, .time_us = now_s * 1000000,
                                  .args_json = args_json};
    return submit_ask_bench_send(&spec);
}

uint32_t submit_ask_bench_outputs(void) {
    return evtest_output_count(&submit_ask_kit_store.bench);
}

bool submit_ask_bench_output(uint32_t index, ev_head *head, const unsigned char **payload) {
    return evtest_output(&submit_ask_kit_store.bench, index, head, payload);
}

uint32_t submit_ask_bench_count_kind(uint16_t kind) {
    uint32_t count = 0;
    uint32_t total = submit_ask_bench_outputs();
    for (uint32_t index = 0; index < total; index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (submit_ask_bench_output(index, &head, &payload) && head.kind == kind) count += 1U;
    }
    return count;
}

bool submit_ask_bench_find_kind(uint16_t kind, uint32_t occur, ev_head *head,
                                const unsigned char **payload) {
    uint32_t seen = 0;
    uint32_t total = submit_ask_bench_outputs();
    for (uint32_t index = 0; index < total; index++) {
        if (!submit_ask_bench_output(index, head, payload) || head->kind != kind) continue;
        if (seen == occur) return true;
        seen += 1U;
    }
    return false;
}

bool submit_ask_bench_read_ready(uint32_t occur, sources_message_ready *out_event) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!submit_ask_bench_find_kind(SOURCES_MESSAGE_READY, occur, &head, &payload)) return false;
    if (head.len != sizeof *out_event) return false;
    memcpy(out_event, payload, sizeof *out_event);
    return true;
}

bool submit_ask_bench_read_seen(uint32_t occur, sources_submit_seen *out_event) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!submit_ask_bench_find_kind(SOURCES_SUBMIT_SEEN, occur, &head, &payload)) return false;
    if (head.len != sizeof *out_event) return false;
    memcpy(out_event, payload, sizeof *out_event);
    return true;
}

bool submit_ask_bench_read_refused(uint32_t occur, sources_submit_refused *out_event) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!submit_ask_bench_find_kind(SOURCES_SUBMIT_REFUSED, occur, &head, &payload)) return false;
    if (head.len != sizeof *out_event) return false;
    memcpy(out_event, payload, sizeof *out_event);
    return true;
}

bool submit_ask_bench_read_answered(uint32_t occur, sources_submit_answered *out_event,
                                    char *out_text, size_t out_cap) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!submit_ask_bench_find_kind(SOURCES_SUBMIT_ANSWERED, occur, &head, &payload)) return false;
    if (head.len < sizeof *out_event) return false;
    memcpy(out_event, payload, sizeof *out_event);
    if (out_event->text_bytes >= out_cap || head.len != sizeof *out_event + out_event->text_bytes) {
        return false;
    }
    if (out_event->text_bytes > 0) memcpy(out_text, payload + sizeof *out_event, out_event->text_bytes);
    out_text[out_event->text_bytes] = '\0';
    return true;
}

static bool submit_ask_bench_reply_bytes(const core_buf_t *render, uint32_t *bytes) {
    size_t used = core_buf_len(render);
    uint32_t used32 = 0;
    if (used > UINT32_MAX) return false;
    memcpy(&used32, &used, sizeof used32);
    *bytes = used32;
    return true;
}

bool submit_ask_bench_read_reply(uint32_t occur, call_reply *out_reply, char *out_text, size_t out_cap) {
    core_buf_t render;
    ev_head head;
    const unsigned char *payload = NULL;
    uint32_t bytes32 = 0;
    if (!submit_ask_bench_find_kind(SOURCES_CALL_REPLY, occur, &head, &payload)) return false;
    if (head.len < sizeof *out_reply) return false;
    memcpy(out_reply, payload, sizeof *out_reply);
    if (head.len != sizeof *out_reply + out_reply->bytes) return false;
    if (!core_buf_init(&render, out_text, out_cap)) return false;
    if (rows_render(payload + sizeof *out_reply, out_reply->bytes, &render) != ROWS_RENDERED) return false;
    if (!submit_ask_bench_reply_bytes(&render, &bytes32)) return false;
    out_reply->bytes = bytes32;
    return true;
}

bool submit_ask_bench_contains_bytes(const unsigned char *haystack, size_t hay_len, const char *needle) {
    size_t need_len = strlen(needle);
    if (need_len == 0 || need_len > hay_len) return false;
    for (size_t index = 0; index <= hay_len - need_len; index++) {
        if (memcmp(haystack + index, needle, need_len) == 0) return true;
    }
    return false;
}

bool submit_ask_bench_all_outputs_lack(const char *needle) {
    uint32_t total = submit_ask_bench_outputs();
    for (uint32_t index = 0; index < total; index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (!submit_ask_bench_output(index, &head, &payload)) return false;
        if (submit_ask_bench_contains_bytes(payload, head.len, needle)) return false;
    }
    return true;
}

void submit_ask_bench_hex_hash(uint8_t byte_val, char out_hex[65]) {
    static const char digits[] = "0123456789abcdef";
    for (size_t index = 0; index < 32; index++) {
        out_hex[index * 2] = digits[(byte_val >> 4) & 0x0F];
        out_hex[index * 2 + 1] = digits[byte_val & 0x0F];
    }
    out_hex[64] = '\0';
}

void submit_ask_bench_hex_u32(uint32_t value, uint8_t tag, char out_hex[65]) {
    static const char digits[] = "0123456789abcdef";
    uint8_t raw[32];
    memset(raw, tag == 0 ? 0x5A : tag, sizeof raw);
    memcpy(raw, &value, sizeof value);
    for (size_t index = 0; index < 32; index++) {
        out_hex[index * 2] = digits[(raw[index] >> 4) & 0x0F];
        out_hex[index * 2 + 1] = digits[raw[index] & 0x0F];
    }
    out_hex[64] = '\0';
}
