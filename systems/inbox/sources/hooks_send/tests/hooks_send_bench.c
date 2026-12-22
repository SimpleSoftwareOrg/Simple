#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "systems/inbox/sources/hooks_send/tests/hooks_send_bench.h"

enum {
    HOOKS_SEND_BENCH_AREA = 262144,
    HOOKS_SEND_BENCH_STEP = 131072,
    HOOKS_SEND_BENCH_JOURNAL = 1048576,
    HOOKS_SEND_BENCH_ANSWER = 65536
};

static _Alignas(8) unsigned char hooks_send_area[HOOKS_SEND_BENCH_AREA];
static _Alignas(8) unsigned char hooks_send_journal[HOOKS_SEND_BENCH_JOURNAL];
static _Alignas(8) unsigned char hooks_send_scratch[HOOKS_SEND_SCRATCH_BYTES];
static _Alignas(8) unsigned char hooks_send_answer_buf[HOOKS_SEND_BENCH_ANSWER];
static _Alignas(8) unsigned char hooks_send_blob_buf[HOOKS_SEND_BENCH_BLOB_CAP];
static uint8_t hooks_send_blob_hash[SOURCES_HASH_BYTES];
static uint32_t hooks_send_blob_len;
static bool hooks_send_blob_set;
static hooks_send_state hooks_send_module_state;
static evtest_kit hooks_send_kit;

static const ev_instance hooks_send_instances[] = {
    {.module = &hooks_send_module, .state = &hooks_send_module_state,
     .state_bytes = sizeof hooks_send_module_state},
};

static const ev_subsystem hooks_send_subsystem = {
    .name = "sources", .catalog = &sources_catalog, .instances = hooks_send_instances, .instance_count = 1};

static const ev_kind_ref hooks_send_inputs[] = {
    {SOURCES_SEND_WANTED, &sources_send_wanted_entry},
    {SOURCES_SEND_WANTED_LONG, &sources_send_wanted_long_entry},
    {SOURCES_SEND_WANTED_PAGE, &sources_send_wanted_page_entry},
    {SOURCES_SEND_CANCEL, &sources_send_cancel_entry},
    {SOURCES_CLOCK_TICK, &clock_tick_entry},
    {SOURCES_OUTCALL_WANT, &outcall_want_entry},
    {SOURCES_OUTCALL_GO, &outcall_go_entry},
    {SOURCES_OUTCALL_ANSWERED_BLOBS, &outcall_answered_blobs_entry},
    {SOURCES_OUTCALL_DONE, &outcall_done_entry},
};

static const unsigned char *hooks_send_bench_blob_lookup(void *context, const unsigned char *hash,
                                                           uint32_t *bytes) {
    (void)context;
    if (!hooks_send_blob_set || hash == NULL || bytes == NULL) return NULL;
    if (memcmp(hash, hooks_send_blob_hash, SOURCES_HASH_BYTES) != 0) return NULL;
    *bytes = hooks_send_blob_len;
    return hooks_send_blob_buf;
}

bool hooks_send_bench_open(void) {
    evtest_config config = {.system_name = "inbox", .subsystem = &hooks_send_subsystem,
                            .module = "sources.hooks_send", .area = hooks_send_area,
                            .area_bytes = sizeof hooks_send_area, .scratch = hooks_send_scratch,
                            .scratch_bytes = sizeof hooks_send_scratch,
                            .system_number = SOURCES_SYSTEM_NUMBER};
    evtest_kit_config extra = {.journal = hooks_send_journal, .journal_bytes = sizeof hooks_send_journal,
                               .step_bytes = HOOKS_SEND_BENCH_STEP, .inputs = hooks_send_inputs,
                               .input_count = sizeof hooks_send_inputs / sizeof hooks_send_inputs[0],
                               .blobs = hooks_send_bench_blob_lookup, .blob_context = NULL};
    memset(&hooks_send_module_state, 0, sizeof hooks_send_module_state);
    memset(hooks_send_blob_hash, 0, sizeof hooks_send_blob_hash);
    hooks_send_blob_len = 0U;
    hooks_send_blob_set = false;
    return evtest_kit_open(&hooks_send_kit, &config, &extra, NULL) == EVTEST_OK;
}

const hooks_send_book *hooks_send_bench_book(void) { return &hooks_send_module_state.book; }
bool hooks_send_bench_refold(void) { return evtest_kit_refold(&hooks_send_kit) == EVTEST_OK; }

void hooks_send_bench_set_blob(const unsigned char *bytes, uint32_t len,
                                 const uint8_t hash[SOURCES_HASH_BYTES]) {
    if (len > sizeof hooks_send_blob_buf) return;
    if (len > 0U && bytes != NULL) memcpy(hooks_send_blob_buf, bytes, len);
    memcpy(hooks_send_blob_hash, hash, SOURCES_HASH_BYTES);
    hooks_send_blob_len = len;
    hooks_send_blob_set = true;
}

static uint8_t hooks_send_bench_fill(uint8_t tag, uint8_t add) {
    uint32_t sum = (uint32_t)(tag + add) & 0xFFU;
    uint8_t out = 0U;
    memcpy(&out, &sum, sizeof out);
    return out;
}

void hooks_send_bench_make_wanted(uint8_t tag, uint64_t send_seq, uint32_t text_bytes,
                                    sources_send_wanted *out_event) {
    memset(out_event, 0, sizeof *out_event);
    out_event->send_seq = send_seq;
    memset(out_event->reply_id, tag, sizeof out_event->reply_id);
    memset(out_event->thread_id, hooks_send_bench_fill(tag, 1U), sizeof out_event->thread_id);
    memset(out_event->recipient_blob_hash, hooks_send_bench_fill(tag, 0x20U), SOURCES_HASH_BYTES);
    memset(out_event->text_hash, hooks_send_bench_fill(tag, 0x40U), SOURCES_HASH_BYTES);
    memset(out_event->recipient_mark_hash, hooks_send_bench_fill(tag, 0x60U), SOURCES_HASH_BYTES);
    out_event->revision = 1U;
    out_event->text_bytes = text_bytes;
    out_event->recipient_blob_bytes = HOOKS_SEND_BENCH_NAME_BYTES;
    out_event->approved_by = 1U;
    out_event->channel = 4U;
}

bool hooks_send_bench_send_wanted(const sources_send_wanted *event) {
    evtest_event wrapped = {.kind = SOURCES_SEND_WANTED, .len = sizeof *event, .payload = event,
                            .time_us = (int64_t)HOOKS_SEND_BENCH_BASE_S * 1000000LL, .stored = true};
    return evtest_kit_step(&hooks_send_kit, &wrapped) == EVTEST_OK;
}

bool hooks_send_bench_send_wanted_long(const sources_send_wanted *event) {
    evtest_event wrapped = {.kind = SOURCES_SEND_WANTED_LONG, .len = sizeof *event, .payload = event,
                            .time_us = (int64_t)HOOKS_SEND_BENCH_BASE_S * 1000000LL, .stored = true};
    return evtest_kit_step(&hooks_send_kit, &wrapped) == EVTEST_OK;
}

void hooks_send_bench_make_page_wanted(uint8_t tag, uint64_t send_seq, uint32_t text_bytes,
                                       sources_send_wanted_page *out_event) {
    memset(out_event, 0, sizeof *out_event);
    out_event->send_seq = send_seq;
    memset(out_event->reply_id, tag, sizeof out_event->reply_id);
    memset(out_event->thread_id, hooks_send_bench_fill(tag, 1U), sizeof out_event->thread_id);
    memset(out_event->recipient_blob_hash, hooks_send_bench_fill(tag, 0x20U), SOURCES_HASH_BYTES);
    memset(out_event->text_hash, hooks_send_bench_fill(tag, 0x40U), SOURCES_HASH_BYTES);
    memset(out_event->recipient_mark_hash, hooks_send_bench_fill(tag, 0x60U), SOURCES_HASH_BYTES);
    out_event->window_closes_utc = (int64_t)HOOKS_SEND_BENCH_BASE_S + 3600LL;
    out_event->revision = 1U;
    out_event->text_bytes = text_bytes;
    out_event->recipient_blob_bytes = HOOKS_SEND_BENCH_NAME_BYTES;
    out_event->approved_by = 1U;
    out_event->channel = 3U;
}

bool hooks_send_bench_send_wanted_page(const sources_send_wanted_page *event) {
    evtest_event wrapped = {.kind = SOURCES_SEND_WANTED_PAGE, .len = sizeof *event, .payload = event,
                            .time_us = (int64_t)HOOKS_SEND_BENCH_BASE_S * 1000000LL, .stored = true};
    return evtest_kit_step(&hooks_send_kit, &wrapped) == EVTEST_OK;
}

bool hooks_send_bench_send_cancel(const uint8_t reply_id[16], uint8_t reason) {
    sources_send_cancel event = {.reason = reason};
    evtest_event wrapped = {.kind = SOURCES_SEND_CANCEL, .len = sizeof event, .payload = &event,
                            .time_us = (int64_t)HOOKS_SEND_BENCH_BASE_S * 1000000LL, .stored = true};
    memcpy(event.reply_id, reply_id, 16U);
    return evtest_kit_step(&hooks_send_kit, &wrapped) == EVTEST_OK;
}

bool hooks_send_bench_cancel_event(const sources_send_cancel *event) {
    evtest_event wrapped = {.kind = SOURCES_SEND_CANCEL, .len = sizeof *event, .payload = event,
                            .time_us = (int64_t)HOOKS_SEND_BENCH_BASE_S * 1000000LL, .stored = true};
    return evtest_kit_step(&hooks_send_kit, &wrapped) == EVTEST_OK;
}

bool hooks_send_bench_want_event(const outcall_want *event) {
    evtest_event wrapped = {.kind = SOURCES_OUTCALL_WANT, .len = sizeof *event, .payload = event,
                            .time_us = (int64_t)HOOKS_SEND_BENCH_BASE_S * 1000000LL, .stored = false};
    return evtest_kit_step(&hooks_send_kit, &wrapped) == EVTEST_OK;
}

bool hooks_send_bench_tick(uint32_t at_s) {
    clock_tick event = {.at_s = at_s, .asked_s = at_s};
    evtest_event wrapped = {.kind = SOURCES_CLOCK_TICK, .len = sizeof event, .payload = &event,
                            .time_us = (int64_t)at_s * 1000000LL, .stored = false};
    return evtest_kit_step(&hooks_send_kit, &wrapped) == EVTEST_OK;
}

bool hooks_send_bench_go_raw(const outcall_go *event) {
    evtest_event wrapped = {.kind = SOURCES_OUTCALL_GO, .len = sizeof *event, .payload = event,
                            .time_us = (int64_t)HOOKS_SEND_BENCH_BASE_S * 1000000LL, .stored = false};
    return evtest_kit_step(&hooks_send_kit, &wrapped) == EVTEST_OK;
}

static uint16_t hooks_send_bench_service(uint16_t operation) {
    if (operation == SOURCES_OP_REPLY_INSTAGRAM_COMMENT ||
        operation == SOURCES_OP_REPLY_INSTAGRAM_MESSAGE) {
        return SOURCES_SERVICE_INSTAGRAM_SEND;
    }
    return SOURCES_SERVICE_PAGE_SEND;
}

bool hooks_send_bench_go_for_at(const hooks_send_item *item, int64_t when_us) {
    hooks_send_arg arg = {.send_seq = item->send_seq};
    outcall_go event = {.starts = 1U, .call = item->call,
                        .service = hooks_send_bench_service(item->operation),
                        .operation = item->operation, .budget_ms = HOOKS_SEND_BUDGET_MS,
                        .attempt = item->attempts};
    evtest_event wrapped;
    memcpy(arg.reply_id, item->reply_id, 16U);
    memcpy(event.arg, &arg, sizeof arg);
    wrapped = (evtest_event){.kind = SOURCES_OUTCALL_GO, .len = sizeof event, .payload = &event,
                             .time_us = when_us, .stored = false};
    return evtest_kit_step(&hooks_send_kit, &wrapped) == EVTEST_OK;
}

bool hooks_send_bench_go_for(const hooks_send_item *item) {
    return hooks_send_bench_go_for_at(item, (int64_t)HOOKS_SEND_BENCH_BASE_S * 1000000LL);
}

static bool hooks_send_bench_answer_fill(const hooks_send_answer_spec *spec, uint64_t go_seq,
                                           uint32_t *out_total) {
    uint32_t tail_len = spec->in_blob != 0U ? 0U : spec->body_len;
    outcall_answered_blobs head = {.go_seq = go_seq, .retry_after_s = spec->retry_after_s,
                                   .body_bytes = tail_len, .status = spec->status,
                                   .outcome = spec->driver_outcome, .in_blob = spec->in_blob,
                                   .exchanged = spec->exchanged};
    size_t head_size = sizeof head;
    if (head_size > sizeof hooks_send_answer_buf || tail_len > sizeof hooks_send_answer_buf - head_size) {
        return false;
    }
    if (spec->in_blob != 0U) memcpy(head.blob_hash, spec->blob_hash, SOURCES_HASH_BYTES);
    memcpy(hooks_send_answer_buf, &head, sizeof head);
    if (tail_len > 0U && spec->body != NULL) {
        memcpy(hooks_send_answer_buf + sizeof head, spec->body, tail_len);
    }
    head_size += tail_len;
    memcpy(out_total, &head_size, sizeof *out_total);
    return true;
}

bool hooks_send_bench_answer(const hooks_send_answer_spec *spec, uint64_t go_seq) {
    uint32_t total = 0U;
    if (!hooks_send_bench_answer_fill(spec, go_seq, &total)) return false;
    evtest_event wrapped = {.kind = SOURCES_OUTCALL_ANSWERED_BLOBS, .len = total,
                            .payload = hooks_send_answer_buf,
                            .time_us = (int64_t)HOOKS_SEND_BENCH_BASE_S * 1000000LL, .stored = false};
    return evtest_kit_step(&hooks_send_kit, &wrapped) == EVTEST_OK;
}

bool hooks_send_bench_answer_raw(const outcall_answered_blobs *event, const unsigned char *tail,
                                 uint32_t tail_bytes) {
    size_t total = sizeof *event;
    uint32_t total32 = 0U;
    evtest_event wrapped;
    if (tail_bytes > sizeof hooks_send_answer_buf - total) return false;
    memcpy(hooks_send_answer_buf, event, sizeof *event);
    if (tail_bytes > 0U && tail != NULL) memcpy(hooks_send_answer_buf + total, tail, tail_bytes);
    total += tail_bytes;
    memcpy(&total32, &total, sizeof total32);
    wrapped = (evtest_event){.kind = SOURCES_OUTCALL_ANSWERED_BLOBS, .len = total32,
                             .payload = hooks_send_answer_buf,
                             .time_us = (int64_t)HOOKS_SEND_BENCH_BASE_S * 1000000LL, .stored = false};
    return evtest_kit_step(&hooks_send_kit, &wrapped) == EVTEST_OK;
}

bool hooks_send_bench_answer_inline(uint16_t status, const char *json, uint32_t retry_s, uint64_t go_seq) {
    size_t len = strlen(json);
    uint32_t body_len = 0U;
    if (len > OUTCALL_ANSWERED_TAIL_MAX) return false;
    memcpy(&body_len, &len, sizeof body_len);
    hooks_send_answer_spec spec = {.body = (const unsigned char *)json, .body_len = body_len,
                                     .status = status, .driver_outcome = HOOKS_SEND_DRIVER_ANSWERED,
                                     .exchanged = 1U, .retry_after_s = retry_s};
    return hooks_send_bench_answer(&spec, go_seq);
}

bool hooks_send_bench_done(const hooks_send_done_spec *spec) {
    uint16_t service = spec->service != 0U ? spec->service : SOURCES_SERVICE_PAGE_SEND;
    outcall_done event = {.call = spec->call, .service = service,
                          .operation = SOURCES_OP_REPLY_COMMENT, .retry_after_s = spec->retry_s,
                          .http_status = spec->status, .outcome = spec->outcome, .attempts = 1U};
    evtest_event wrapped = {.kind = SOURCES_OUTCALL_DONE, .len = sizeof event, .payload = &event,
                            .time_us = (int64_t)HOOKS_SEND_BENCH_BASE_S * 1000000LL, .stored = false};
    if (spec->done_arg != NULL) memcpy(event.done_arg, spec->done_arg, sizeof *spec->done_arg);
    return evtest_kit_step(&hooks_send_kit, &wrapped) == EVTEST_OK;
}

bool hooks_send_bench_done_event(const outcall_done *event) {
    evtest_event wrapped = {.kind = SOURCES_OUTCALL_DONE, .len = sizeof *event, .payload = event,
                            .time_us = (int64_t)HOOKS_SEND_BENCH_BASE_S * 1000000LL, .stored = false};
    return evtest_kit_step(&hooks_send_kit, &wrapped) == EVTEST_OK;
}

bool hooks_send_bench_started(void) {
    return evtest_kit_start(&hooks_send_kit, 2U, (int64_t)HOOKS_SEND_BENCH_BASE_S * 1000000LL) == EVTEST_OK;
}

uint32_t hooks_send_bench_output_count(void) {
    return evtest_output_count(&hooks_send_kit.bench);
}

uint32_t hooks_send_bench_count_kind(uint16_t kind) {
    uint32_t count = 0U;
    uint32_t total = evtest_output_count(&hooks_send_kit.bench);
    for (uint32_t index = 0U; index < total; index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (evtest_output(&hooks_send_kit.bench, index, &head, &payload) && head.kind == kind) count += 1U;
    }
    return count;
}

bool hooks_send_bench_find_kind(uint16_t kind, uint32_t occur, ev_head *head, const unsigned char **payload) {
    uint32_t seen = 0U;
    uint32_t total = evtest_output_count(&hooks_send_kit.bench);
    for (uint32_t index = 0U; index < total; index++) {
        if (!evtest_output(&hooks_send_kit.bench, index, head, payload) || head->kind != kind) continue;
        if (seen == occur) return true;
        seen += 1U;
    }
    return false;
}

static core_str_t hooks_send_bench_slice(const char *base, uint32_t *cursor, uint32_t size) {
    core_str_t part = {base + *cursor, size};
    *cursor += size;
    return part;
}

bool hooks_send_bench_unpack_req(const unsigned char *payload, uint32_t len, hooks_send_req_parts *parts) {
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
    parts->method = hooks_send_bench_slice(base, &cursor, parts->fixed.method_bytes);
    parts->host = hooks_send_bench_slice(base, &cursor, parts->fixed.host_bytes);
    parts->path = hooks_send_bench_slice(base, &cursor, parts->fixed.path_bytes);
    parts->content_type = hooks_send_bench_slice(base, &cursor, parts->fixed.type_bytes);
    parts->auth = hooks_send_bench_slice(base, &cursor, parts->fixed.auth_bytes);
    (void)hooks_send_bench_slice(base, &cursor, parts->fixed.capture_bytes);
    parts->body = hooks_send_bench_slice(base, &cursor, parts->fixed.body_bytes);
    return true;
}

bool hooks_send_bench_all_outputs_lack(const char *needle) {
    uint32_t total = evtest_output_count(&hooks_send_kit.bench);
    size_t need_len = strlen(needle);
    for (uint32_t index = 0U; index < total; index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (!evtest_output(&hooks_send_kit.bench, index, &head, &payload)) return false;
        if (need_len > head.len) continue;
        for (size_t pos = 0U; pos <= (size_t)head.len - need_len; pos++) {
            if (memcmp(payload + pos, needle, need_len) == 0) return false;
        }
    }
    return true;
}
