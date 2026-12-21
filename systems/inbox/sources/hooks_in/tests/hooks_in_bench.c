#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "systems/inbox/sources/hooks_in/tests/hooks_in_bench.h"

enum {
    HOOKS_IN_AREA_BYTES = 131072,
    HOOKS_IN_STEP_BYTES = 65536,
    HOOKS_IN_JOURNAL_BYTES = 4194304,
    HOOKS_IN_CFG_ROOM_BYTES = 512
};

static _Alignas(8) unsigned char hooks_in_area_room[HOOKS_IN_AREA_BYTES];
static _Alignas(8) unsigned char hooks_in_journal_room[HOOKS_IN_JOURNAL_BYTES];
static _Alignas(8) unsigned char hooks_in_scratch_room[HOOKS_IN_SCRATCH_BYTES];
static _Alignas(8) unsigned char hooks_in_blob_room[HOOKS_IN_BENCH_MAX_BLOB_BYTES];
static _Alignas(8) unsigned char hooks_in_cfg_room[HOOKS_IN_CFG_ROOM_BYTES];
static uint8_t hooks_in_blob_hash[SOURCES_HASH_BYTES];
static uint32_t hooks_in_blob_len;
static bool hooks_in_blob_set;

static hooks_in_state hooks_in_module_state;
static evtest_kit hooks_in_kit_store;

static const ev_instance hooks_in_instances[] = {
    {.module = &hooks_in_module, .state = &hooks_in_module_state, .state_bytes = sizeof hooks_in_module_state},
};

static const ev_subsystem hooks_in_subsystem = {
    .name = "sources", .catalog = &sources_catalog, .instances = hooks_in_instances, .instance_count = 1};

static const ev_kind_ref hooks_in_inputs[] = {
    {SOURCES_HOOK_RECEIVED, &sources_hook_received_entry},
};

static const unsigned char *hooks_in_bench_blob_lookup(void *context, const unsigned char *hash, uint32_t *bytes) {
    (void)context;
    if (!hooks_in_blob_set || hash == NULL || bytes == NULL) return NULL;
    if (memcmp(hash, hooks_in_blob_hash, SOURCES_HASH_BYTES) != 0) return NULL;
    *bytes = hooks_in_blob_len;
    return hooks_in_blob_room;
}

bool hooks_in_bench_open(void) {
    evtest_config config = {.system_name = "inbox", .subsystem = &hooks_in_subsystem, .module = "sources.hooks_in",
                            .area = hooks_in_area_room, .area_bytes = sizeof hooks_in_area_room,
                            .scratch = hooks_in_scratch_room, .scratch_bytes = sizeof hooks_in_scratch_room,
                            .system_number = SOURCES_SYSTEM_NUMBER};
    evtest_kit_config extra = {.journal = hooks_in_journal_room, .journal_bytes = sizeof hooks_in_journal_room,
                               .step_bytes = HOOKS_IN_STEP_BYTES, .inputs = hooks_in_inputs,
                               .input_count = sizeof hooks_in_inputs / sizeof hooks_in_inputs[0],
                               .blobs = hooks_in_bench_blob_lookup, .blob_context = NULL};
    memset(&hooks_in_module_state, 0, sizeof hooks_in_module_state);
    hooks_in_bench_clear_blob();
    return evtest_kit_open(&hooks_in_kit_store, &config, &extra, NULL) == EVTEST_OK;
}

const hooks_in_book *hooks_in_bench_book(void) { return &hooks_in_module_state.book; }
bool hooks_in_bench_refold(void) { return evtest_kit_refold(&hooks_in_kit_store) == EVTEST_OK; }

void hooks_in_bench_put_blob(const unsigned char *bytes, uint32_t length,
                             const uint8_t hash[SOURCES_HASH_BYTES]) {
    if (length > sizeof hooks_in_blob_room || hash == NULL) return;
    if (length > 0 && bytes != NULL) memcpy(hooks_in_blob_room, bytes, length);
    memcpy(hooks_in_blob_hash, hash, SOURCES_HASH_BYTES);
    hooks_in_blob_len = length;
    hooks_in_blob_set = true;
}

void hooks_in_bench_clear_blob(void) {
    memset(hooks_in_blob_hash, 0, sizeof hooks_in_blob_hash);
    hooks_in_blob_len = 0;
    hooks_in_blob_set = false;
}

static bool hooks_in_bench_size_u32(size_t value, size_t limit, uint32_t *out_value) {
    if (value > limit) return false;
    memcpy(out_value, &value, sizeof *out_value);
    return true;
}

bool hooks_in_bench_set_settings(uint32_t dm_window_s, uint32_t comment_window_s,
                                 const hooks_in_bench_account *accounts, uint8_t count) {
    sources_hook_settings cfg = {.dm_window_s = dm_window_s, .comment_window_s = comment_window_s,
                                 .account_count = count};
    uint32_t total = 0;
    size_t raw_total = sizeof cfg + (size_t)count * SOURCES_HOOK_ACCOUNT_BYTES;
    if (count > SOURCES_HOOK_ACCOUNTS_MAX || !hooks_in_bench_size_u32(raw_total, sizeof hooks_in_cfg_room, &total)) {
        return false;
    }
    memset(hooks_in_cfg_room, 0, total);
    memcpy(hooks_in_cfg_room, &cfg, sizeof cfg);
    for (uint8_t index = 0; index < count; index++) {
        sources_hook_account row;
        memset(&row, 0, sizeof row);
        row.product = accounts[index].product;
        if (!hooks_in_account_hash(core_str_from_cstr(accounts[index].account_id), row.account_hash)) return false;
        memcpy(hooks_in_cfg_room + sizeof cfg + (uint32_t)index * sizeof row, &row, sizeof row);
    }
    return hooks_in_bench_fold_raw(SOURCES_HOOK_SETTINGS, hooks_in_cfg_room, total,
                                   (int64_t)HOOKS_IN_BENCH_BASE_TIME_S * 1000000);
}

bool hooks_in_bench_set_one_account(uint8_t product, const char *account_id) {
    hooks_in_bench_account pair = {.product = product, .account_id = account_id};
    return hooks_in_bench_set_settings(0, 0, &pair, 1);
}

bool hooks_in_bench_deliver(const hooks_in_bench_delivery *spec, uint8_t out_hash[SOURCES_HASH_BYTES]) {
    sources_hook_received event;
    evtest_event wrapped;
    if (spec == NULL) return false;
    memset(&event, 0, sizeof event);
    if (!sha256_of(spec->length > 0 && spec->bytes != NULL ? spec->bytes : (const unsigned char *)"",
                   spec->length, event.blob_hash)) {
        return false;
    }
    if (spec->store_blob != 0) hooks_in_bench_put_blob(spec->bytes, spec->length, event.blob_hash);
    else hooks_in_bench_clear_blob();
    if (out_hash != NULL) memcpy(out_hash, event.blob_hash, SOURCES_HASH_BYTES);
    event.arrived_utc = spec->arrived_utc;
    event.byte_count = spec->claimed_bytes;
    event.product = spec->product;
    wrapped = (evtest_event){.kind = SOURCES_HOOK_RECEIVED, .len = sizeof event, .payload = &event,
                             .time_us = spec->arrived_utc * 1000000, .stored = false};
    return evtest_kit_step(&hooks_in_kit_store, &wrapped) == EVTEST_OK;
}

bool hooks_in_bench_deliver_json(uint8_t product, int64_t arrived_utc, const char *json,
                                 uint8_t out_hash[SOURCES_HASH_BYTES]) {
    uint32_t length = 0;
    hooks_in_bench_delivery spec;
    if (!hooks_in_bench_size_u32(strlen(json), HOOKS_IN_BENCH_MAX_BLOB_BYTES, &length)) return false;
    memset(&spec, 0, sizeof spec);
    spec.bytes = (const unsigned char *)json;
    spec.arrived_utc = arrived_utc;
    spec.length = length;
    spec.claimed_bytes = length;
    spec.product = product;
    spec.store_blob = 1;
    return hooks_in_bench_deliver(&spec, out_hash);
}

bool hooks_in_bench_fold_raw(uint16_t kind, const void *payload, uint32_t length, int64_t time_us) {
    evtest_event wrapped = {.kind = kind, .len = length, .payload = payload, .time_us = time_us, .stored = true};
    return evtest_kit_fold(&hooks_in_kit_store, &wrapped) == EVTEST_OK;
}

uint32_t hooks_in_bench_outputs(void) { return evtest_output_count(&hooks_in_kit_store.bench); }

bool hooks_in_bench_output(uint32_t index, ev_head *head, const unsigned char **payload) {
    return evtest_output(&hooks_in_kit_store.bench, index, head, payload);
}

uint32_t hooks_in_bench_count_kind(uint16_t kind) {
    uint32_t count = 0;
    uint32_t total = hooks_in_bench_outputs();
    for (uint32_t index = 0; index < total; index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (hooks_in_bench_output(index, &head, &payload) && head.kind == kind) count += 1U;
    }
    return count;
}

bool hooks_in_bench_find_kind(uint16_t kind, uint32_t occur, ev_head *head, const unsigned char **payload) {
    uint32_t seen = 0;
    uint32_t total = hooks_in_bench_outputs();
    for (uint32_t index = 0; index < total; index++) {
        if (!hooks_in_bench_output(index, head, payload) || head->kind != kind) continue;
        if (seen == occur) return true;
        seen += 1U;
    }
    return false;
}

bool hooks_in_bench_read_ready(uint32_t occur, sources_message_ready *out_event) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!hooks_in_bench_find_kind(SOURCES_MESSAGE_READY, occur, &head, &payload)) return false;
    if (head.len != sizeof *out_event) return false;
    memcpy(out_event, payload, sizeof *out_event);
    return true;
}

bool hooks_in_bench_read_window(uint32_t occur, sources_message_window *out_event) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!hooks_in_bench_find_kind(SOURCES_MESSAGE_WINDOW, occur, &head, &payload)) return false;
    if (head.len != sizeof *out_event) return false;
    memcpy(out_event, payload, sizeof *out_event);
    return true;
}

bool hooks_in_bench_read_span(uint32_t occur, sources_text_span *out_event) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!hooks_in_bench_find_kind(SOURCES_TEXT_SPAN, occur, &head, &payload)) return false;
    if (head.len != sizeof *out_event) return false;
    memcpy(out_event, payload, sizeof *out_event);
    return true;
}

bool hooks_in_bench_read_seen(uint32_t occur, sources_hook_seen *out_event) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!hooks_in_bench_find_kind(SOURCES_HOOK_SEEN, occur, &head, &payload)) return false;
    if (head.len != sizeof *out_event) return false;
    memcpy(out_event, payload, sizeof *out_event);
    return true;
}

bool hooks_in_bench_read_recipient(uint32_t occur, sources_recipient_blob *out_event) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!hooks_in_bench_find_kind(SOURCES_RECIPIENT_BLOB_LONG, occur, &head, &payload)) return false;
    if (head.len != sizeof *out_event) return false;
    memcpy(out_event, payload, sizeof *out_event);
    return true;
}

bool hooks_in_bench_read_ended(uint32_t occur, sources_hook_ended *out_event) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!hooks_in_bench_find_kind(SOURCES_HOOK_ENDED, occur, &head, &payload)) return false;
    if (head.len != sizeof *out_event) return false;
    memcpy(out_event, payload, sizeof *out_event);
    return true;
}

bool hooks_in_bench_contains_bytes(const unsigned char *haystack, size_t hay_len, const char *needle) {
    size_t need_len = strlen(needle);
    if (need_len == 0 || need_len > hay_len) return false;
    for (size_t index = 0; index <= hay_len - need_len; index++) {
        if (memcmp(haystack + index, needle, need_len) == 0) return true;
    }
    return false;
}

bool hooks_in_bench_all_outputs_lack(const char *needle) {
    uint32_t total = hooks_in_bench_outputs();
    for (uint32_t index = 0; index < total; index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (!hooks_in_bench_output(index, &head, &payload)) return false;
        if (hooks_in_bench_contains_bytes(payload, head.len, needle)) return false;
    }
    return true;
}
