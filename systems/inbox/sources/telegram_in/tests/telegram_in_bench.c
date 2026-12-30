#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/fmt/sha256/sha256.h"
#include "lib/sim/testfit/testfit.h"
#include "systems/inbox/sources/telegram_in/tests/telegram_in_bench.h"

enum {
    AREA_BYTES = 131072,
    STEP_BYTES = 65536,
    JOURNAL_BYTES = 4194304,
    ANSWER_BUF_BYTES = 65536
};

static _Alignas(8) unsigned char area_room[AREA_BYTES];
static _Alignas(8) unsigned char journal_room[JOURNAL_BYTES];
static _Alignas(8) unsigned char scratch_room[TELEGRAM_IN_SCRATCH_BYTES];
static _Alignas(8) unsigned char answer_room[ANSWER_BUF_BYTES];
static _Alignas(8) unsigned char blob_room[BENCH_MAX_BLOB_BYTES];
static uint8_t blob_room_hash[SOURCES_HASH_BYTES];
static uint32_t blob_room_len;
static bool blob_room_set;

static telegram_in_state module_state;
static evtest_kit kit_store;

static const ev_instance instances[] = {
    {.module = &telegram_in_module, .state = &module_state, .state_bytes = sizeof module_state},
};

static const ev_subsystem subsystem = {
    .name = "sources", .catalog = &sources_catalog, .instances = instances, .instance_count = 1};

static const ev_kind_ref inputs[] = {
    {SOURCES_CLOCK_TICK, &clock_tick_entry},
    {SOURCES_OUTCALL_GO, &outcall_go_entry},
    {SOURCES_OUTCALL_ANSWERED, &outcall_answered_entry},
    {SOURCES_OUTCALL_DONE, &outcall_done_entry},
};

static const unsigned char *telegram_in_bench_blob_lookup(void *context, const unsigned char *hash, uint32_t *bytes) {
    (void)context;
    if (!blob_room_set || hash == NULL || bytes == NULL) return NULL;
    if (memcmp(hash, blob_room_hash, SOURCES_HASH_BYTES) != 0) return NULL;
    *bytes = blob_room_len;
    return blob_room;
}

bool telegram_in_bench_open(void) {
    evtest_config config = {.system_name = "inbox", .subsystem = &subsystem, .module = "sources.telegram_in",
                            .area = area_room, .area_bytes = sizeof area_room,
                            .scratch = scratch_room, .scratch_bytes = sizeof scratch_room,
                            .system_number = SOURCES_SYSTEM_NUMBER};
    evtest_kit_config extra = {.journal = journal_room, .journal_bytes = sizeof journal_room,
                               .step_bytes = STEP_BYTES, .inputs = inputs,
                               .input_count = sizeof inputs / sizeof inputs[0],
                               .blobs = telegram_in_bench_blob_lookup, .blob_context = NULL};
    memset(&module_state, 0, sizeof module_state);
    telegram_in_bench_clear_blob_fixture();
    return evtest_kit_open(&kit_store, &config, &extra, NULL) == EVTEST_OK;
}

evtest_kit *telegram_in_bench_kit(void) { return &kit_store; }
const telegram_in_poll *telegram_in_bench_poll(void) { return &module_state.poll; }
bool telegram_in_bench_refold(void) { return evtest_kit_refold(&kit_store) == EVTEST_OK; }

void telegram_in_bench_set_blob_fixture(const unsigned char *bytes, uint32_t len, const uint8_t hash[SOURCES_HASH_BYTES]) {
    if (len > sizeof blob_room) return;
    if (len > 0 && bytes != NULL) memcpy(blob_room, bytes, len);
    memcpy(blob_room_hash, hash, SOURCES_HASH_BYTES);
    blob_room_len = len;
    blob_room_set = true;
}

void telegram_in_bench_clear_blob_fixture(void) {
    memset(blob_room_hash, 0, sizeof blob_room_hash);
    blob_room_len = 0;
    blob_room_set = false;
}

bool telegram_in_bench_add_chat(int64_t chat_id) {
    sources_chat_change event = {.channel = SOURCES_CHANNEL_TELEGRAM};
    evtest_event wrapped = {.kind = SOURCES_CHAT_ADDED, .len = sizeof event, .payload = &event,
                            .time_us = (int64_t)BENCH_BASE_TIME_S * 1000000, .stored = true};
    if (!telegram_in_chat_hash(chat_id, event.chat_hash)) return false;
    return evtest_kit_fold(&kit_store, &wrapped) == EVTEST_OK;
}

bool telegram_in_bench_remove_chat(int64_t chat_id) {
    sources_chat_change event = {.channel = SOURCES_CHANNEL_TELEGRAM};
    evtest_event wrapped = {.kind = SOURCES_CHAT_REMOVED, .len = sizeof event, .payload = &event,
                            .time_us = (int64_t)BENCH_BASE_TIME_S * 1000000, .stored = true};
    if (!telegram_in_chat_hash(chat_id, event.chat_hash)) return false;
    return evtest_kit_fold(&kit_store, &wrapped) == EVTEST_OK;
}

bool telegram_in_bench_set_settings(uint32_t period_s, uint16_t timeout_s, uint8_t limit) {
    sources_settings_set event = {.period_s = period_s, .timeout_s = timeout_s,
                                  .limit = limit, .channel = SOURCES_CHANNEL_TELEGRAM};
    evtest_event wrapped = {.kind = SOURCES_SETTINGS_SET, .len = sizeof event, .payload = &event,
                            .time_us = (int64_t)BENCH_BASE_TIME_S * 1000000, .stored = true};
    return evtest_kit_fold(&kit_store, &wrapped) == EVTEST_OK;
}

bool telegram_in_bench_tick(uint32_t at_s) {
    clock_tick event = {.at_s = at_s, .asked_s = at_s};
    evtest_event wrapped = {.kind = SOURCES_CLOCK_TICK, .len = sizeof event, .payload = &event,
                            .time_us = (int64_t)at_s * 1000000, .stored = false};
    return evtest_kit_step(&kit_store, &wrapped) == EVTEST_OK;
}

bool telegram_in_bench_go(const outcall_go *event) {
    evtest_event wrapped = {.kind = SOURCES_OUTCALL_GO, .len = sizeof *event, .payload = event,
                            .time_us = (int64_t)BENCH_BASE_TIME_S * 1000000, .stored = false};
    return evtest_kit_step(&kit_store, &wrapped) == EVTEST_OK;
}

bool telegram_in_bench_done_service(uint16_t service, uint8_t outcome, uint32_t retry_after_s) {
    outcall_done event = {.call = module_state.poll.call, .service = service,
                          .operation = SOURCES_OP_GET_UPDATES, .retry_after_s = retry_after_s,
                          .outcome = outcome, .attempts = 1};
    evtest_event wrapped = {.kind = SOURCES_OUTCALL_DONE, .len = sizeof event, .payload = &event,
                            .time_us = (int64_t)BENCH_BASE_TIME_S * 1000000, .stored = false};
    return evtest_kit_step(&kit_store, &wrapped) == EVTEST_OK;
}

bool telegram_in_bench_done(uint8_t outcome, uint32_t retry_after_s) {
    return telegram_in_bench_done_service(SOURCES_SERVICE_TELEGRAM, outcome, retry_after_s);
}

static bool size_to_u32(size_t value, uint32_t limit, uint32_t *out) {
    if (value > (size_t)limit) return false;
    memcpy(out, &value, sizeof *out);
    return true;
}

static void ensure_active_go(void) {
    outcall_go go_event;
    if (module_state.poll.stopped_reason != SOURCES_STOP_NONE) return;
    if (module_state.poll.in_flight == 0 || module_state.poll.go_active != 0) return;
    memset(&go_event, 0, sizeof go_event);
    go_event.call = module_state.poll.call;
    go_event.service = SOURCES_SERVICE_TELEGRAM;
    go_event.operation = SOURCES_OP_GET_UPDATES;
    go_event.budget_ms = TELEGRAM_IN_REQUEST_BUDGET_MS;
    go_event.attempt = 1;
    evtest_event wrapped = {.kind = SOURCES_OUTCALL_GO, .len = sizeof go_event, .payload = &go_event,
                            .time_us = (int64_t)BENCH_BASE_TIME_S * 1000000, .stored = true};
    testfit_sure(evtest_kit_fold(&kit_store, &wrapped) == EVTEST_OK);
}

static void fill_answer_head(const bench_answer_spec *spec, uint32_t tail_len, outcall_answered *head) {
    memset(head, 0, sizeof *head);
    head->go_seq = module_state.poll.go_active != 0 ? module_state.poll.go_seq : 1;
    head->retry_after_s = spec->retry_after_s;
    head->body_bytes = tail_len;
    head->status = spec->status;
    head->outcome = spec->driver_outcome;
    head->in_blob = spec->in_blob;
    head->exchanged = 1;
    if (spec->in_blob != 0) memcpy(head->blob_hash, spec->blob_hash, SOURCES_HASH_BYTES);
}

static bool telegram_in_bench_deliver_answer(const bench_answer_spec *spec, uint64_t go_seq_override,
                                             uint32_t body_bytes_override, bool ensure_go) {
    outcall_answered head;
    uint32_t tail_len = spec->in_blob != 0 ? 0U : spec->body_len;
    uint32_t total = 0;
    if (sizeof head + tail_len > sizeof answer_room) return false;
    if (ensure_go) ensure_active_go();
    fill_answer_head(spec, tail_len, &head);
    if (go_seq_override != 0) head.go_seq = go_seq_override;
    if (body_bytes_override != 0) head.body_bytes = body_bytes_override;
    memcpy(answer_room, &head, sizeof head);
    if (tail_len > 0 && spec->body != NULL) memcpy(answer_room + sizeof head, spec->body, tail_len);
    if (!size_to_u32(sizeof head + tail_len, sizeof answer_room, &total)) return false;
    evtest_event wrapped = {.kind = SOURCES_OUTCALL_ANSWERED, .len = total,
                            .payload = answer_room, .time_us = (int64_t)BENCH_BASE_TIME_S * 1000000,
                            .stored = false};
    return evtest_kit_step(&kit_store, &wrapped) == EVTEST_OK;
}

bool telegram_in_bench_answer(const bench_answer_spec *spec) {
    return telegram_in_bench_deliver_answer(spec, 0, 0, true);
}

static bool telegram_in_bench_inline_spec(uint16_t status, const char *json, bench_answer_spec *spec) {
    uint32_t body_len = 0;
    memset(spec, 0, sizeof *spec);
    if (!size_to_u32(strlen(json), OUTCALL_ANSWERED_TAIL_MAX, &body_len)) return false;
    spec->body = (const unsigned char *)json;
    spec->body_len = body_len;
    spec->status = status;
    spec->driver_outcome = TELEGRAM_IN_DRIVER_ANSWERED;
    return true;
}

bool telegram_in_bench_answer_inline(uint16_t status, const char *json) {
    bench_answer_spec spec;
    if (!telegram_in_bench_inline_spec(status, json, &spec)) return false;
    return telegram_in_bench_answer(&spec);
}

bool telegram_in_bench_answer_without_go(uint16_t status, const char *json) {
    bench_answer_spec spec;
    if (!telegram_in_bench_inline_spec(status, json, &spec)) return false;
    return telegram_in_bench_deliver_answer(&spec, 0, 0, false);
}

bool telegram_in_bench_answer_stale_go_seq(uint16_t status, const char *json) {
    bench_answer_spec spec;
    uint64_t wrong_go_seq;
    if (!telegram_in_bench_inline_spec(status, json, &spec)) return false;
    ensure_active_go();
    wrong_go_seq = module_state.poll.go_seq + 1U;
    return telegram_in_bench_deliver_answer(&spec, wrong_go_seq, 0, false);
}

bool telegram_in_bench_answer_claimed_bytes(uint16_t status, const char *json, uint32_t claimed_bytes) {
    bench_answer_spec spec;
    if (!telegram_in_bench_inline_spec(status, json, &spec)) return false;
    return telegram_in_bench_deliver_answer(&spec, 0, claimed_bytes, true);
}

bool telegram_in_bench_fold_raw(uint16_t kind, const void *payload, uint32_t length) {
    evtest_event wrapped = {.kind = kind, .len = length, .payload = payload,
                            .time_us = (int64_t)BENCH_BASE_TIME_S * 1000000, .stored = true};
    return evtest_kit_fold(&kit_store, &wrapped) == EVTEST_OK;
}

bool telegram_in_bench_fill_long_number(char *room, size_t capacity, const char *prefix, const char *suffix) {
    core_buf_t buffer;
    if (room == NULL || capacity == 0 || !core_buf_init(&buffer, room, capacity)) return false;
    core_buf_put_str(&buffer, core_str_from_cstr(prefix));
    for (uint32_t index = 0; index < 16385U; index++) core_buf_put_char(&buffer, '9');
    core_buf_put_str(&buffer, core_str_from_cstr(suffix));
    return !core_buf_overflow(&buffer);
}

bool telegram_in_bench_fill_long_text(char *room, size_t capacity, const char *prefix, const char *suffix) {
    core_buf_t buffer;
    if (room == NULL || capacity == 0 || !core_buf_init(&buffer, room, capacity)) return false;
    core_buf_put_str(&buffer, core_str_from_cstr(prefix));
    for (uint32_t index = 0; index < 16385U; index++) core_buf_put_char(&buffer, 'a');
    core_buf_put_str(&buffer, core_str_from_cstr(suffix));
    return !core_buf_overflow(&buffer);
}

bool telegram_in_bench_fill_many_updates(char *room, size_t capacity, uint32_t count) {
    core_buf_t buffer;
    if (room == NULL || capacity == 0 || !core_buf_init(&buffer, room, capacity)) return false;
    core_buf_put_str(&buffer, core_str_from_cstr("{\"ok\":true,\"result\":["));
    for (uint32_t index = 0; index < count; index++) {
        if (index > 0) core_buf_put_char(&buffer, ',');
        core_buf_put_str(&buffer, core_str_from_cstr("{\"update_id\":"));
        core_buf_put_u64(&buffer, (uint64_t)index);
        core_buf_put_char(&buffer, '}');
    }
    core_buf_put_str(&buffer, core_str_from_cstr("]}"));
    return !core_buf_overflow(&buffer);
}

bool telegram_in_bench_answer_blob(uint16_t status, const char *json, uint8_t out_hash[SOURCES_HASH_BYTES]) {
    size_t len = strlen(json);
    uint32_t body_len = 0;
    if (!size_to_u32(len, BENCH_MAX_BLOB_BYTES, &body_len)) return false;
    bench_answer_spec spec = {.body_len = body_len, .status = status,
                              .driver_outcome = TELEGRAM_IN_DRIVER_ANSWERED, .in_blob = 1};
    if (!sha256_of(json, len, spec.blob_hash)) return false;
    telegram_in_bench_set_blob_fixture((const unsigned char *)json, body_len, spec.blob_hash);
    if (out_hash != NULL) memcpy(out_hash, spec.blob_hash, SOURCES_HASH_BYTES);
    return telegram_in_bench_answer(&spec);
}

uint32_t telegram_in_bench_outputs(void) { return evtest_output_count(&kit_store.bench); }

bool telegram_in_bench_output(uint32_t index, ev_head *head, const unsigned char **payload) {
    return evtest_output(&kit_store.bench, index, head, payload);
}

uint32_t telegram_in_bench_count_kind(uint16_t kind) {
    uint32_t count = 0;
    uint32_t total = telegram_in_bench_outputs();
    for (uint32_t index = 0; index < total; index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (telegram_in_bench_output(index, &head, &payload) && head.kind == kind) count += 1U;
    }
    return count;
}

bool telegram_in_bench_find_kind(uint16_t kind, uint32_t occur, ev_head *head, const unsigned char **payload) {
    uint32_t seen = 0;
    uint32_t total = telegram_in_bench_outputs();
    for (uint32_t index = 0; index < total; index++) {
        if (!telegram_in_bench_output(index, head, payload) || head->kind != kind) continue;
        if (seen == occur) return true;
        seen += 1U;
    }
    return false;
}

static core_str_t take_slice(const char *base, uint32_t *cursor, uint32_t size) {
    core_str_t part = {base + *cursor, size};
    *cursor += size;
    return part;
}

bool telegram_in_bench_unpack_request(const unsigned char *payload, uint32_t len, bench_req_parts *parts) {
    uint32_t cursor = sizeof(outcall_request);
    if (payload == NULL || len < sizeof(outcall_request) || parts == NULL) return false;
    memset(parts, 0, sizeof *parts);
    memcpy(&parts->fixed, payload, sizeof parts->fixed);
    uint64_t need = (uint64_t)cursor + parts->fixed.method_bytes + parts->fixed.host_bytes +
                    parts->fixed.path_bytes + parts->fixed.type_bytes + parts->fixed.auth_bytes +
                    parts->fixed.capture_bytes + parts->fixed.body_bytes;
    if (need != len) return false;
    const char *base = (const char *)payload;
    parts->method = take_slice(base, &cursor, parts->fixed.method_bytes);
    parts->host = take_slice(base, &cursor, parts->fixed.host_bytes);
    parts->path = take_slice(base, &cursor, parts->fixed.path_bytes);
    parts->content_type = take_slice(base, &cursor, parts->fixed.type_bytes);
    parts->auth = take_slice(base, &cursor, parts->fixed.auth_bytes);
    parts->capture = take_slice(base, &cursor, parts->fixed.capture_bytes);
    parts->body = take_slice(base, &cursor, parts->fixed.body_bytes);
    return true;
}

bool telegram_in_bench_contains_bytes(const unsigned char *haystack, size_t hay_len, const char *needle) {
    size_t need_len = strlen(needle);
    if (need_len == 0 || need_len > hay_len) return false;
    for (size_t index = 0; index <= hay_len - need_len; index++) {
        if (memcmp(haystack + index, needle, need_len) == 0) return true;
    }
    return false;
}

bool telegram_in_bench_all_outputs_lack(const char *needle) {
    uint32_t total = telegram_in_bench_outputs();
    for (uint32_t index = 0; index < total; index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (!telegram_in_bench_output(index, &head, &payload)) return false;
        if (telegram_in_bench_contains_bytes(payload, head.len, needle)) return false;
    }
    return true;
}

uint32_t telegram_in_bench_stored_bytes_of_outputs(void) {
    uint32_t sum = 0;
    uint32_t total = telegram_in_bench_outputs();
    for (uint32_t index = 0; index < total; index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (!telegram_in_bench_output(index, &head, &payload)) return 0;
        uint32_t padded = (head.len + 7U) & ~7U;
        sum += EV_RECORD_EVENT_OVERHEAD + padded;
    }
    return sum;
}
