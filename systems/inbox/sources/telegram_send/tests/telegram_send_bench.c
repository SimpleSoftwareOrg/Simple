#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "systems/inbox/sources/telegram_send/tests/telegram_send_bench.h"

enum {
    TG_SEND_BENCH_AREA = 262144,
    TG_SEND_BENCH_STEP = 131072,
    TG_SEND_BENCH_JOURNAL = 1048576,
    TG_SEND_BENCH_ANSWER = 65536
};

static _Alignas(8) unsigned char tg_send_area[TG_SEND_BENCH_AREA];
static _Alignas(8) unsigned char tg_send_journal[TG_SEND_BENCH_JOURNAL];
static _Alignas(8) unsigned char tg_send_scratch[TELEGRAM_SEND_SCRATCH_BYTES];
static _Alignas(8) unsigned char tg_send_answer_buf[TG_SEND_BENCH_ANSWER];
static _Alignas(8) unsigned char tg_send_blob_buf[TELEGRAM_SEND_BENCH_BLOB_CAP];
static uint8_t tg_send_blob_hash[SOURCES_HASH_BYTES];
static uint32_t tg_send_blob_len;
static bool tg_send_blob_set;
static telegram_send_state tg_send_state;
static evtest_kit tg_send_kit;

static const ev_instance tg_send_instances[] = {
    {.module = &telegram_send_module, .state = &tg_send_state, .state_bytes = sizeof tg_send_state},
};

static const ev_subsystem tg_send_subsystem = {
    .name = "sources", .catalog = &sources_catalog, .instances = tg_send_instances, .instance_count = 1};

static const ev_kind_ref tg_send_inputs[] = {
    {SOURCES_SEND_WANTED, &sources_send_wanted_entry},
    {SOURCES_SEND_CANCEL, &sources_send_cancel_entry},
    {SOURCES_CLOCK_TICK, &clock_tick_entry},
    {SOURCES_OUTCALL_GO, &outcall_go_entry},
    {SOURCES_OUTCALL_ANSWERED_BLOBS, &outcall_answered_blobs_entry},
    {SOURCES_OUTCALL_DONE, &outcall_done_entry},
};

static const unsigned char *telegram_send_bench_blob_lookup(void *context, const unsigned char *hash,
                                                            uint32_t *bytes) {
    (void)context;
    if (!tg_send_blob_set || hash == NULL || bytes == NULL) return NULL;
    if (memcmp(hash, tg_send_blob_hash, SOURCES_HASH_BYTES) != 0) return NULL;
    *bytes = tg_send_blob_len;
    return tg_send_blob_buf;
}

bool telegram_send_bench_open(void) {
    evtest_config config = {.system_name = "inbox", .subsystem = &tg_send_subsystem,
                            .module = "sources.telegram_send", .area = tg_send_area,
                            .area_bytes = sizeof tg_send_area, .scratch = tg_send_scratch,
                            .scratch_bytes = sizeof tg_send_scratch, .system_number = SOURCES_SYSTEM_NUMBER};
    evtest_kit_config extra = {.journal = tg_send_journal, .journal_bytes = sizeof tg_send_journal,
                               .step_bytes = TG_SEND_BENCH_STEP, .inputs = tg_send_inputs,
                               .input_count = sizeof tg_send_inputs / sizeof tg_send_inputs[0],
                               .blobs = telegram_send_bench_blob_lookup, .blob_context = NULL};
    memset(&tg_send_state, 0, sizeof tg_send_state);
    memset(tg_send_blob_hash, 0, sizeof tg_send_blob_hash);
    tg_send_blob_len = 0U;
    tg_send_blob_set = false;
    return evtest_kit_open(&tg_send_kit, &config, &extra, NULL) == EVTEST_OK;
}

const telegram_send_book *telegram_send_bench_book(void) { return &tg_send_state.book; }
bool telegram_send_bench_refold(void) { return evtest_kit_refold(&tg_send_kit) == EVTEST_OK; }

void telegram_send_bench_set_blob(const unsigned char *bytes, uint32_t len,
                                  const uint8_t hash[SOURCES_HASH_BYTES]) {
    if (len > sizeof tg_send_blob_buf) return;
    if (len > 0U && bytes != NULL) memcpy(tg_send_blob_buf, bytes, len);
    memcpy(tg_send_blob_hash, hash, SOURCES_HASH_BYTES);
    tg_send_blob_len = len;
    tg_send_blob_set = true;
}

static int tg_send_bench_fill(uint32_t base, uint32_t add) {
    uint32_t sum = (base + add) & 0xFFU;
    int out = 0;
    memcpy(&out, &sum, sizeof out);
    return out;
}

void telegram_send_bench_make_wanted(uint8_t tag, uint64_t send_seq, uint32_t text_bytes,
                                     sources_send_wanted *out_event) {
    memset(out_event, 0, sizeof *out_event);
    out_event->send_seq = send_seq;
    memset(out_event->reply_id, tag, sizeof out_event->reply_id);
    memset(out_event->thread_id, tg_send_bench_fill(tag, 1U), sizeof out_event->thread_id);
    memset(out_event->recipient_blob_hash, tg_send_bench_fill(tag, 0x20U), SOURCES_HASH_BYTES);
    memset(out_event->text_hash, tg_send_bench_fill(tag, 0x40U), SOURCES_HASH_BYTES);
    memset(out_event->recipient_mark_hash, tg_send_bench_fill(tag, 0x60U), SOURCES_HASH_BYTES);
    out_event->revision = 1U;
    out_event->text_bytes = text_bytes;
    out_event->recipient_blob_bytes = 11U;
    out_event->approved_by = 1U;
    out_event->channel = 1U;
}

bool telegram_send_bench_send_wanted(const sources_send_wanted *event) {
    evtest_event wrapped = {.kind = SOURCES_SEND_WANTED, .len = sizeof *event, .payload = event,
                            .time_us = (int64_t)TELEGRAM_SEND_BENCH_BASE_S * 1000000LL, .stored = true};
    return evtest_kit_step(&tg_send_kit, &wrapped) == EVTEST_OK;
}

bool telegram_send_bench_send_cancel(const uint8_t reply_id[16], uint8_t reason) {
    sources_send_cancel event = {.reason = reason};
    evtest_event wrapped = {.kind = SOURCES_SEND_CANCEL, .len = sizeof event, .payload = &event,
                            .time_us = (int64_t)TELEGRAM_SEND_BENCH_BASE_S * 1000000LL, .stored = true};
    memcpy(event.reply_id, reply_id, 16U);
    return evtest_kit_step(&tg_send_kit, &wrapped) == EVTEST_OK;
}

bool telegram_send_bench_tick(uint32_t at_s) {
    clock_tick event = {.at_s = at_s, .asked_s = at_s};
    evtest_event wrapped = {.kind = SOURCES_CLOCK_TICK, .len = sizeof event, .payload = &event,
                            .time_us = (int64_t)at_s * 1000000LL, .stored = false};
    return evtest_kit_step(&tg_send_kit, &wrapped) == EVTEST_OK;
}

bool telegram_send_bench_go_raw(const outcall_go *event) {
    evtest_event wrapped = {.kind = SOURCES_OUTCALL_GO, .len = sizeof *event, .payload = event,
                            .time_us = (int64_t)TELEGRAM_SEND_BENCH_BASE_S * 1000000LL, .stored = false};
    return evtest_kit_step(&tg_send_kit, &wrapped) == EVTEST_OK;
}

bool telegram_send_bench_go_for(const telegram_send_item *item) {
    telegram_send_arg arg = {.send_seq = item->send_seq};
    outcall_go event = {.starts = 1U, .call = item->call, .service = SOURCES_SERVICE_TELEGRAM_SEND,
                        .operation = SOURCES_OP_SEND_MESSAGE, .budget_ms = TELEGRAM_SEND_BUDGET_MS,
                        .attempt = item->attempts};
    memcpy(arg.reply_id, item->reply_id, 16U);
    memcpy(event.arg, &arg, sizeof arg);
    return telegram_send_bench_go_raw(&event);
}

bool telegram_send_bench_answer(const telegram_send_answer_spec *spec, uint64_t go_seq) {
    uint32_t tail_len = spec->in_blob != 0U ? 0U : spec->body_len;
    outcall_answered_blobs head = {.go_seq = go_seq, .retry_after_s = spec->retry_after_s,
                                   .body_bytes = tail_len, .status = spec->status,
                                   .outcome = spec->driver_outcome, .in_blob = spec->in_blob,
                                   .exchanged = spec->exchanged};
    size_t head_size = sizeof head;
    uint32_t total = 0U;
    if (head_size > sizeof tg_send_answer_buf || tail_len > sizeof tg_send_answer_buf - head_size) return false;
    head_size += tail_len;
    memcpy(&total, &head_size, sizeof total);
    if (spec->in_blob != 0U) memcpy(head.blob_hash, spec->blob_hash, SOURCES_HASH_BYTES);
    memcpy(tg_send_answer_buf, &head, sizeof head);
    if (tail_len > 0U && spec->body != NULL) memcpy(tg_send_answer_buf + sizeof head, spec->body, tail_len);
    evtest_event wrapped = {.kind = SOURCES_OUTCALL_ANSWERED_BLOBS, .len = total,
                            .payload = tg_send_answer_buf,
                            .time_us = (int64_t)TELEGRAM_SEND_BENCH_BASE_S * 1000000LL, .stored = false};
    return evtest_kit_step(&tg_send_kit, &wrapped) == EVTEST_OK;
}

bool telegram_send_bench_answer_inline(uint16_t status, const char *json, uint32_t retry_s, uint64_t go_seq) {
    size_t len = strlen(json);
    uint32_t body_len = 0U;
    if (len > OUTCALL_ANSWERED_TAIL_MAX) return false;
    memcpy(&body_len, &len, sizeof body_len);
    telegram_send_answer_spec spec = {.body = (const unsigned char *)json, .body_len = body_len,
                                      .status = status, .driver_outcome = TELEGRAM_SEND_DRIVER_ANSWERED,
                                      .exchanged = 1U, .retry_after_s = retry_s};
    return telegram_send_bench_answer(&spec, go_seq);
}

bool telegram_send_bench_done(const telegram_send_done_spec *spec) {
    outcall_done event = {.call = spec->call, .service = SOURCES_SERVICE_TELEGRAM_SEND,
                          .operation = SOURCES_OP_SEND_MESSAGE, .retry_after_s = spec->retry_s,
                          .http_status = spec->status, .outcome = spec->outcome, .attempts = 1U};
    evtest_event wrapped = {.kind = SOURCES_OUTCALL_DONE, .len = sizeof event, .payload = &event,
                            .time_us = (int64_t)TELEGRAM_SEND_BENCH_BASE_S * 1000000LL, .stored = false};
    if (spec->done_arg != NULL) memcpy(event.done_arg, spec->done_arg, sizeof *spec->done_arg);
    return evtest_kit_step(&tg_send_kit, &wrapped) == EVTEST_OK;
}

bool telegram_send_bench_started(void) {
    return evtest_kit_start(&tg_send_kit, 2U, (int64_t)TELEGRAM_SEND_BENCH_BASE_S * 1000000LL) == EVTEST_OK;
}

uint32_t telegram_send_bench_count_kind(uint16_t kind) {
    uint32_t count = 0U;
    uint32_t total = evtest_output_count(&tg_send_kit.bench);
    for (uint32_t index = 0U; index < total; index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (evtest_output(&tg_send_kit.bench, index, &head, &payload) && head.kind == kind) count += 1U;
    }
    return count;
}

bool telegram_send_bench_find_kind(uint16_t kind, uint32_t occur, ev_head *head, const unsigned char **payload) {
    uint32_t seen = 0U;
    uint32_t total = evtest_output_count(&tg_send_kit.bench);
    for (uint32_t index = 0U; index < total; index++) {
        if (!evtest_output(&tg_send_kit.bench, index, head, payload) || head->kind != kind) continue;
        if (seen == occur) return true;
        seen += 1U;
    }
    return false;
}

static core_str_t telegram_send_bench_slice(const char *base, uint32_t *cursor, uint32_t size) {
    core_str_t part = {base + *cursor, size};
    *cursor += size;
    return part;
}

bool telegram_send_bench_unpack_req(const unsigned char *payload, uint32_t len, telegram_send_req_parts *parts) {
    uint32_t cursor = sizeof(outcall_request_blobs);
    const char *base = (const char *)payload;
    uint64_t need;
    if (payload == NULL || len < sizeof(outcall_request_blobs) || parts == NULL) return false;
    memset(parts, 0, sizeof *parts);
    memcpy(&parts->fixed, payload, sizeof parts->fixed);
    need = (uint64_t)cursor + parts->fixed.method_bytes + parts->fixed.host_bytes +
           parts->fixed.path_bytes + parts->fixed.type_bytes + parts->fixed.auth_bytes +
           parts->fixed.capture_bytes + parts->fixed.body_bytes;
    if (need != len) return false;
    parts->method = telegram_send_bench_slice(base, &cursor, parts->fixed.method_bytes);
    parts->host = telegram_send_bench_slice(base, &cursor, parts->fixed.host_bytes);
    parts->path = telegram_send_bench_slice(base, &cursor, parts->fixed.path_bytes);
    parts->content_type = telegram_send_bench_slice(base, &cursor, parts->fixed.type_bytes);
    (void)telegram_send_bench_slice(base, &cursor, parts->fixed.auth_bytes);
    (void)telegram_send_bench_slice(base, &cursor, parts->fixed.capture_bytes);
    parts->body = telegram_send_bench_slice(base, &cursor, parts->fixed.body_bytes);
    return true;
}

bool telegram_send_bench_all_outputs_lack(const char *needle) {
    uint32_t total = evtest_output_count(&tg_send_kit.bench);
    size_t need_len = strlen(needle);
    for (uint32_t index = 0U; index < total; index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (!evtest_output(&tg_send_kit.bench, index, &head, &payload)) return false;
        if (need_len > head.len) continue;
        for (size_t pos = 0U; pos <= (size_t)head.len - need_len; pos++) {
            if (memcmp(payload + pos, needle, need_len) == 0) return false;
        }
    }
    return true;
}

evtest_kit *telegram_send_audit_kit(void) { return &tg_send_kit; }
