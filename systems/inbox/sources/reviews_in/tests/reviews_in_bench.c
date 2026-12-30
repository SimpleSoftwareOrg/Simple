#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "lib/sim/testfit/testfit.h"
#include "systems/inbox/sources/reviews_in/tests/reviews_in_bench.h"

enum {
    AREA_BYTES = 131072,
    STEP_BYTES = 65536,
    JOURNAL_BYTES = 4194304,
    ANSWER_BUF_BYTES = 65536
};

typedef struct blob_slot {
    unsigned char bytes[BENCH_MAX_BLOB_BYTES];
    uint8_t hash[SOURCES_HASH_BYTES];
    uint32_t len;
    uint8_t used;
    uint8_t reserved[3];
} blob_slot;

static _Alignas(8) unsigned char area_room[AREA_BYTES];
static _Alignas(8) unsigned char journal_room[JOURNAL_BYTES];
static _Alignas(8) unsigned char scratch_room[REVIEWS_IN_SCRATCH_BYTES];
static _Alignas(8) unsigned char answer_room[ANSWER_BUF_BYTES];
static blob_slot blob_slots[BENCH_MAX_BLOBS];
static uint32_t blob_next;

static reviews_in_state module_state;
static evtest_kit kit_store;

static const ev_instance instances[] = {
    {.module = &reviews_in_module, .state = &module_state, .state_bytes = sizeof module_state},
};

static const ev_subsystem subsystem = {
    .name = "sources", .catalog = &sources_catalog, .instances = instances, .instance_count = 1};

static const ev_kind_ref inputs[] = {
    {SOURCES_CLOCK_TICK, &clock_tick_entry},
    {SOURCES_OUTCALL_GO, &outcall_go_entry},
    {SOURCES_OUTCALL_ANSWERED, &outcall_answered_entry},
    {SOURCES_OUTCALL_DONE, &outcall_done_entry},
};

static const unsigned char *reviews_in_bench_blob_lookup(void *context, const unsigned char *hash, uint32_t *bytes) {
    (void)context;
    if (hash == NULL || bytes == NULL) return NULL;
    for (uint32_t index = 0; index < BENCH_MAX_BLOBS; index++) {
        if (blob_slots[index].used == 0) continue;
        if (memcmp(blob_slots[index].hash, hash, SOURCES_HASH_BYTES) != 0) continue;
        *bytes = blob_slots[index].len;
        return blob_slots[index].bytes;
    }
    return NULL;
}

bool reviews_in_bench_open_bare(void) {
    evtest_config config = {.system_name = "inbox", .subsystem = &subsystem, .module = "sources.reviews_in",
                            .area = area_room, .area_bytes = sizeof area_room,
                            .scratch = scratch_room, .scratch_bytes = sizeof scratch_room,
                            .system_number = SOURCES_SYSTEM_NUMBER};
    evtest_kit_config extra = {.journal = journal_room, .journal_bytes = sizeof journal_room,
                               .step_bytes = STEP_BYTES, .inputs = inputs,
                               .input_count = sizeof inputs / sizeof inputs[0],
                               .blobs = reviews_in_bench_blob_lookup, .blob_context = NULL};
    memset(&module_state, 0, sizeof module_state);
    reviews_in_bench_clear_blobs();
    return evtest_kit_open(&kit_store, &config, &extra, NULL) == EVTEST_OK;
}

bool reviews_in_bench_open(void) {
    return reviews_in_bench_open_bare() && reviews_in_bench_set_target("100001", "200002");
}

const reviews_in_poll *reviews_in_bench_poll(void) { return &module_state.poll; }
evtest_kit *reviews_in_bench_kit(void) { return &kit_store; }
bool reviews_in_bench_refold(void) { return evtest_kit_refold(&kit_store) == EVTEST_OK; }

void reviews_in_bench_clear_blobs(void) {
    for (uint32_t index = 0; index < BENCH_MAX_BLOBS; index++) {
        blob_slots[index].used = 0;
        blob_slots[index].len = 0;
        memset(blob_slots[index].hash, 0, SOURCES_HASH_BYTES);
    }
    blob_next = 0;
}

bool reviews_in_bench_put_blob(const unsigned char *bytes, uint32_t len, const uint8_t hash[SOURCES_HASH_BYTES]) {
    uint32_t slot = blob_next % BENCH_MAX_BLOBS;
    if (len > BENCH_MAX_BLOB_BYTES || hash == NULL) return false;
    if (len > 0 && bytes != NULL) memcpy(blob_slots[slot].bytes, bytes, len);
    memcpy(blob_slots[slot].hash, hash, SOURCES_HASH_BYTES);
    blob_slots[slot].len = len;
    blob_slots[slot].used = 1;
    blob_next += 1U;
    return true;
}

bool reviews_in_bench_set_settings(uint32_t period_s, uint16_t cold_start_days) {
    sources_reviews_settings event = {.period_s = period_s, .cold_start_days = cold_start_days,
                                      .channel = SOURCES_CHANNEL_REVIEWS};
    evtest_event wrapped = {.kind = SOURCES_REVIEWS_SETTINGS, .len = sizeof event, .payload = &event,
                            .time_us = (int64_t)BENCH_BASE_TIME_S * 1000000, .stored = true};
    return evtest_kit_fold(&kit_store, &wrapped) == EVTEST_OK;
}

bool reviews_in_bench_set_target(const char *account, const char *location) {
    sources_reviews_target target;
    size_t account_len = strlen(account);
    size_t location_len = strlen(location);
    uint8_t account_u8 = 0U;
    uint8_t location_u8 = 0U;
    memset(&target, 0, sizeof target);
    if (account_len == 0U || account_len > SOURCES_REVIEWS_TARGET_MAX_BYTES) return false;
    if (location_len == 0U || location_len > SOURCES_REVIEWS_TARGET_MAX_BYTES) return false;
    memcpy(target.account, account, account_len);
    memcpy(target.location, location, location_len);
    memcpy(&account_u8, &account_len, sizeof account_u8);
    memcpy(&location_u8, &location_len, sizeof location_u8);
    target.account_bytes = account_u8;
    target.location_bytes = location_u8;
    evtest_event wrapped = {.kind = SOURCES_REVIEWS_TARGET, .len = sizeof target, .payload = &target,
                            .time_us = (int64_t)BENCH_BASE_TIME_S * 1000000, .stored = true};
    return evtest_kit_fold(&kit_store, &wrapped) == EVTEST_OK;
}

bool reviews_in_bench_enable(uint8_t enabled) {
    sources_source_enabled_set event = {.channel = SOURCES_CHANNEL_REVIEWS, .enabled = enabled};
    evtest_event wrapped = {.kind = SOURCES_SOURCE_ENABLED_SET, .len = sizeof event, .payload = &event,
                            .time_us = (int64_t)BENCH_BASE_TIME_S * 1000000, .stored = true};
    return evtest_kit_fold(&kit_store, &wrapped) == EVTEST_OK;
}

bool reviews_in_bench_set_mark(int64_t mark_utc, uint32_t mark_nanos) {
    sources_reviews_mark event = {.mark_utc = mark_utc, .mark_nanos = mark_nanos,
                                  .call = 1, .channel = SOURCES_CHANNEL_REVIEWS};
    evtest_event wrapped = {.kind = SOURCES_REVIEWS_MARK, .len = sizeof event, .payload = &event,
                            .time_us = (int64_t)BENCH_BASE_TIME_S * 1000000, .stored = true};
    return evtest_kit_fold(&kit_store, &wrapped) == EVTEST_OK;
}

bool reviews_in_bench_tick(uint32_t at_s) {
    clock_tick event = {.at_s = at_s, .asked_s = at_s};
    evtest_event wrapped = {.kind = SOURCES_CLOCK_TICK, .len = sizeof event, .payload = &event,
                            .time_us = (int64_t)at_s * 1000000, .stored = false};
    return evtest_kit_step(&kit_store, &wrapped) == EVTEST_OK;
}

bool reviews_in_bench_go(const outcall_go *event) {
    evtest_event wrapped = {.kind = SOURCES_OUTCALL_GO, .len = sizeof *event, .payload = event,
                            .time_us = (int64_t)BENCH_BASE_TIME_S * 1000000, .stored = false};
    return evtest_kit_step(&kit_store, &wrapped) == EVTEST_OK;
}

bool reviews_in_bench_go_from_want(uint32_t occur) {
    ev_head head;
    const unsigned char *payload = NULL;
    outcall_want want;
    outcall_go go_event;
    if (!reviews_in_bench_find_kind(SOURCES_OUTCALL_WANT, occur, &head, &payload)) return false;
    memcpy(&want, payload, sizeof want);
    memset(&go_event, 0, sizeof go_event);
    go_event.call = want.call;
    go_event.service = want.service;
    go_event.operation = want.operation;
    go_event.budget_ms = want.budget_ms;
    go_event.attempt = 1;
    memcpy(go_event.arg, want.arg, sizeof go_event.arg);
    return reviews_in_bench_go(&go_event);
}

bool reviews_in_bench_done(uint16_t operation, uint8_t outcome, uint32_t retry_after_s) {
    outcall_done event = {.call = module_state.poll.call, .service = SOURCES_SERVICE_REVIEWS,
                          .operation = operation, .retry_after_s = retry_after_s,
                          .outcome = outcome, .attempts = 1};
    evtest_event wrapped = {.kind = SOURCES_OUTCALL_DONE, .len = sizeof event, .payload = &event,
                            .time_us = (int64_t)BENCH_BASE_TIME_S * 1000000, .stored = false};
    return evtest_kit_step(&kit_store, &wrapped) == EVTEST_OK;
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
    go_event.service = SOURCES_SERVICE_REVIEWS;
    go_event.operation = SOURCES_OP_LIST_REVIEWS;
    if (module_state.poll.refresh_pending != 0) go_event.operation = SOURCES_OP_REFRESH_TOKEN;
    go_event.budget_ms = REVIEWS_IN_REQUEST_BUDGET_MS;
    go_event.attempt = 1;
    evtest_event wrapped = {.kind = SOURCES_OUTCALL_GO, .len = sizeof go_event, .payload = &go_event,
                            .time_us = (int64_t)BENCH_BASE_TIME_S * 1000000, .stored = true};
    testfit_sure(evtest_kit_fold(&kit_store, &wrapped) == EVTEST_OK);
}

static void fill_answer_head(const bench_answer_spec *spec, uint32_t tail_len, outcall_answered *head) {
    memset(head, 0, sizeof *head);
    head->go_seq = spec->go_seq != 0 ? spec->go_seq :
                   (module_state.poll.go_active != 0 ? module_state.poll.go_seq : 1);
    head->retry_after_s = spec->retry_after_s;
    head->body_bytes = tail_len;
    head->captured = spec->captured;
    head->status = spec->status;
    head->outcome = spec->driver_outcome;
    head->in_blob = spec->in_blob;
    head->exchanged = 1;
    if (spec->in_blob != 0) memcpy(head->blob_hash, spec->blob_hash, SOURCES_HASH_BYTES);
}

bool reviews_in_bench_answer(const bench_answer_spec *spec) {
    outcall_answered head;
    uint32_t tail_len = spec->in_blob != 0 ? 0U : spec->body_len;
    uint32_t total = 0;
    if (sizeof head + tail_len > sizeof answer_room) return false;
    ensure_active_go();
    fill_answer_head(spec, tail_len, &head);
    memcpy(answer_room, &head, sizeof head);
    if (tail_len > 0 && spec->body != NULL) memcpy(answer_room + sizeof head, spec->body, tail_len);
    if (!size_to_u32(sizeof head + tail_len, sizeof answer_room, &total)) return false;
    evtest_event wrapped = {.kind = SOURCES_OUTCALL_ANSWERED, .len = total,
                            .payload = answer_room, .time_us = (int64_t)BENCH_BASE_TIME_S * 1000000,
                            .stored = false};
    return evtest_kit_step(&kit_store, &wrapped) == EVTEST_OK;
}

bool reviews_in_bench_answer_inline(uint16_t status, const char *json) {
    uint32_t body_len = 0;
    if (!size_to_u32(strlen(json), OUTCALL_ANSWERED_TAIL_MAX, &body_len)) return false;
    bench_answer_spec spec = {.body = (const unsigned char *)json, .body_len = body_len,
                              .status = status, .driver_outcome = REVIEWS_IN_DRIVER_ANSWERED};
    return reviews_in_bench_answer(&spec);
}

bool reviews_in_bench_answer_blob(uint16_t status, const char *json, uint8_t out_hash[SOURCES_HASH_BYTES]) {
    size_t len = strlen(json);
    uint32_t body_len = 0;
    if (!size_to_u32(len, BENCH_MAX_BLOB_BYTES, &body_len)) return false;
    bench_answer_spec spec = {.body_len = body_len, .status = status,
                              .driver_outcome = REVIEWS_IN_DRIVER_ANSWERED, .in_blob = 1};
    if (!sha256_of(json, len, spec.blob_hash)) return false;
    if (!reviews_in_bench_put_blob((const unsigned char *)json, body_len, spec.blob_hash)) return false;
    if (out_hash != NULL) memcpy(out_hash, spec.blob_hash, SOURCES_HASH_BYTES);
    return reviews_in_bench_answer(&spec);
}

bool reviews_in_bench_answer_refresh(uint16_t status, uint32_t captured, uint32_t retry_after_s) {
    bench_answer_spec spec = {.status = status, .captured = captured, .retry_after_s = retry_after_s,
                              .driver_outcome = REVIEWS_IN_DRIVER_ANSWERED};
    return reviews_in_bench_answer(&spec);
}

uint32_t reviews_in_bench_outputs(void) { return evtest_output_count(&kit_store.bench); }

bool reviews_in_bench_output(uint32_t index, ev_head *head, const unsigned char **payload) {
    return evtest_output(&kit_store.bench, index, head, payload);
}

uint32_t reviews_in_bench_count_kind(uint16_t kind) {
    uint32_t count = 0;
    uint32_t total = reviews_in_bench_outputs();
    for (uint32_t index = 0; index < total; index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (reviews_in_bench_output(index, &head, &payload) && head.kind == kind) count += 1U;
    }
    return count;
}

bool reviews_in_bench_find_kind(uint16_t kind, uint32_t occur, ev_head *head, const unsigned char **payload) {
    uint32_t seen = 0;
    uint32_t total = reviews_in_bench_outputs();
    for (uint32_t index = 0; index < total; index++) {
        if (!reviews_in_bench_output(index, head, payload) || head->kind != kind) continue;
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

bool reviews_in_bench_unpack_request(const unsigned char *payload, uint32_t len, bench_req_parts *parts) {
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

bool reviews_in_bench_contains_bytes(const unsigned char *haystack, size_t hay_len, const char *needle) {
    size_t need_len = strlen(needle);
    if (need_len == 0 || need_len > hay_len) return false;
    for (size_t index = 0; index <= hay_len - need_len; index++) {
        if (memcmp(haystack + index, needle, need_len) == 0) return true;
    }
    return false;
}

bool reviews_in_bench_all_outputs_lack(const char *needle) {
    uint32_t total = reviews_in_bench_outputs();
    for (uint32_t index = 0; index < total; index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (!reviews_in_bench_output(index, &head, &payload)) return false;
        if (reviews_in_bench_contains_bytes(payload, head.len, needle)) return false;
    }
    return true;
}

bool reviews_in_bench_fold_all_except_kind(uint16_t skip_kind) {
    uint32_t total = reviews_in_bench_outputs();
    for (uint32_t index = 0; index < total; index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (!reviews_in_bench_output(index, &head, &payload)) return false;
        if (head.kind == skip_kind) continue;
        evtest_event wrapped = {.kind = head.kind, .len = head.len, .payload = payload,
                                .time_us = head.time_us, .stored = true};
        if (evtest_kit_fold(&kit_store, &wrapped) != EVTEST_OK) return false;
    }
    return true;
}
