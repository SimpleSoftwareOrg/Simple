#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evlink/tests/link_kit.h"
#include "lib/sim/simrng/simrng.h"
#include "lib/sim/testfit/testfit.h"

enum {
    KIT_FILES = 4,
    KIT_DATA_CAP = 2 * 1024 * 1024,
    KIT_STORE_BYTES = KIT_DATA_CAP + 65536,
    KIT_KINDS = 256,
    KIT_REFS = 1024,
    KIT_INSTANCES = 8,
    KIT_PLANS = 2,
    KIT_BLOCKS = 3,
    KIT_SEARCH_BLOCK = 2,
    KIT_SEARCH_COST = 1000
};

static _Alignas(16) unsigned char g_store[KIT_STORE_BYTES];
static _Alignas(8) unsigned char g_buffer[KIT_AREA_BYTES];
static _Alignas(8) unsigned char g_body[RAWFILE_MAX_BODY_BYTES];
static _Alignas(8) unsigned char g_windows[KIT_BLOCKS][EV_MAX_SYSTEMS * (uint32_t)KIT_WINDOW_BYTES];
static unsigned char g_copy[KIT_DATA_CAP];
static simfs_t g_fs;
static simrng_t g_rng;
static evplan g_plans[KIT_PLANS];
static _Alignas(8) evplan_kind g_kinds[KIT_PLANS][KIT_KINDS];
static _Alignas(8) evplan_ref g_refs[KIT_PLANS][KIT_REFS];
static _Alignas(8) evplan_instance g_instances[KIT_PLANS][KIT_INSTANCES];

bool link_kit_start(void) {
    if (simfs_storage_bytes(KIT_FILES, KIT_DATA_CAP) > KIT_STORE_BYTES) return false;
    simrng_seed(&g_rng, 7);
    return simfs_init(&g_fs, (simfs_storage){g_store, sizeof g_store}, KIT_FILES, KIT_DATA_CAP);
}

simfs_t *link_kit_fs(void) {
    return &g_fs;
}

static core_str_t kit_name(void) {
    return core_str_from_cstr("links");
}

uint64_t link_kit_file_size(void) {
    ports_kfs_t port = simfs_port(&g_fs);
    size_t size = 0;
    ports_kfs_err_t err = port.ops->read_all(port.ctx, kit_name(), (ports_room_t){NULL, 0}, &size);
    return err == PORTS_KFS_OK || err == PORTS_KFS_E_TOO_BIG ? size : UINT64_MAX;
}

bool evlink_kit_read(uint64_t offset, unsigned char *into, uint32_t count) {
    ports_kfs_t port = simfs_port(&g_fs);
    size_t got = 0;
    return port.ops->read_at(port.ctx, kit_name(), (ports_kfs_window_t){offset, into, count}, &got) == PORTS_KFS_OK && got == count;
}

bool kit_flip_file_byte(uint64_t offset) {
    ports_kfs_t port = simfs_port(&g_fs);
    uint64_t size = link_kit_file_size();
    size_t got = 0;
    if (size > sizeof g_copy || offset >= size) return false;
    if (port.ops->read_at(port.ctx, kit_name(), (ports_kfs_window_t){0, g_copy, (size_t)size}, &got) != PORTS_KFS_OK) return false;
    g_copy[offset] ^= 0x5Au;
    return port.ops->replace(port.ctx, kit_name(), (ports_bytes_t){g_copy, (size_t)size}, RAWFILE_FILE_MODE) == PORTS_KFS_OK;
}

bool kit_truncate_file(uint64_t size) {
    ports_kfs_t port = simfs_port(&g_fs);
    uint64_t full = link_kit_file_size();
    size_t got = 0;
    if (full > sizeof g_copy || size > full) return false;
    if (port.ops->read_at(port.ctx, kit_name(), (ports_kfs_window_t){0, g_copy, (size_t)full}, &got) != PORTS_KFS_OK) return false;
    return port.ops->replace(port.ctx, kit_name(), (ports_bytes_t){g_copy, (size_t)size}, RAWFILE_FILE_MODE) == PORTS_KFS_OK;
}

const evplan *kit_plan(uint16_t slot, const ev_application *application) {
    evplan_args args;
    evwire_report report;
    if (slot >= KIT_PLANS) return NULL;
    args.application = application;
    args.mode = EVWIRE_BENCH;
    args.tables = (evplan_tables){g_kinds[slot], KIT_KINDS, g_refs[slot], KIT_REFS, g_instances[slot], KIT_INSTANCES};
    if (evplan_build(&g_plans[slot], &args, &report) != EVPLAN_OK) return NULL;
    return &g_plans[slot];
}

static bool kit_visit(void *context, const rawfile_record *record) {
    kit_host *host = context;
    bool stream = record->type == RAWFILE_EVENT || record->type == RAWFILE_RECEIVED;
    if (stream && record->system > 0 && record->system <= EV_MAX_SYSTEMS) {
        host->next_seq[record->system - 1u] = record->head.seq + 1u;
    }
    if (record->type == RAWFILE_EVENT && host->event_count < KIT_MAX_EVENTS) {
        host->events[host->event_count] = (kit_event){record->system, record->head.kind, record->head.len,
                                                      record->head.seq, record->offset};
        host->event_count++;
    }
    if (host->bare) return true;
    host->failure = evlink_apply(&host->links, record);
    return host->failure == EVLINK_OK;
}

static rawfile_open_args kit_args(rawfile_guard *guard, rawfile_visit_fn visit, void *context, bool read_only) {
    rawfile_open_args args;
    memset(&args, 0, sizeof args);
    args.files = simfs_port(&g_fs);
    args.random = simrng_port(&g_rng);
    args.name = kit_name();
    args.guard = guard;
    args.group_max = KIT_GROUP_MAX;
    args.read_only = read_only;
    args.buffer = g_buffer;
    args.buffer_bytes = sizeof g_buffer;
    args.visit = visit;
    args.context = context;
    return args;
}

static void kit_reset(kit_host *host, bool replay, bool bare) {
    uint16_t system;
    host->guard.poisoned = false;
    host->replay = replay;
    host->bare = bare;
    host->failure = EVLINK_OK;
    host->event_count = 0;
    host->pending_events = 0;
    host->used = 0;
    host->delivered = 0;
    for (system = 0; system < EV_MAX_SYSTEMS; system++) host->next_seq[system] = 1;
}

evlink_rc evlink_kit_walk(kit_host *host, const evplan *plan, bool replay) {
    evlink_args links_args = {plan, &host->file, g_windows[replay ? 1 : 0], KIT_WINDOW_BYTES, replay, NULL, 0};
    rawfile_open_args args = kit_args(&host->guard, kit_visit, host, replay);
    rawfile_opened opened;
    rawfile_rc result;
    kit_reset(host, replay, false);
    if (plan == NULL || !evlink_init(&host->links, &links_args)) return EVLINK_ARG;
    result = rawfile_open(&host->file, &args, &opened);
    if (result == RAWFILE_REFUSED) return host->failure;
    return result == RAWFILE_OK ? EVLINK_OK : EVLINK_IO;
}

static bool same_delivery(const evlink_delivery *left, const evlink_delivery *right) {
    const rawfile_record *one = &left->record;
    const rawfile_record *two = &right->record;
    return left->target == right->target && left->kind == right->kind && one->offset == two->offset && one->system == two->system;
}

static evlink_rc peek_in_turns(evlink *links, uint16_t target, evlink_delivery *delivery) {
    evlink_rc result;
    do {
        evlink_allowance allowance = {.left = KIT_SEARCH_COST, .record_cost = KIT_SEARCH_COST, .byte_cost = 0};
        result = evlink_peek_within(links, target, &allowance, delivery);
    } while (result == EVLINK_LATER);
    return result;
}

static evlink_rc same_waiting(evlink *noted, evlink *plain, uint16_t target) {
    evlink_delivery left;
    evlink_delivery right;
    evlink_rc found;
    plain->targets[target].seek = 0;
    do {
        found = evlink_peek(plain, target, &right);
        memset(&plain->targets[target].cursor, 0, sizeof plain->targets[target].cursor);
        if (peek_in_turns(noted, target, &left) != found) return found == EVLINK_IO ? EVLINK_IO : EVLINK_MISMATCH;
        memset(&noted->targets[target].cursor, 0, sizeof noted->targets[target].cursor);
        if (found == EVLINK_OK && !same_delivery(&left, &right)) return EVLINK_MISMATCH;
        evlink_take(noted, target);
        evlink_take(plain, target);
    } while (found == EVLINK_OK);
    return found == EVLINK_END ? EVLINK_OK : found;
}

static evlink_rc finds_what_a_full_search_finds(const kit_host *host) {
    static evlink noted;
    static evlink plain;
    evlink_rc result = EVLINK_OK;
    noted = host->links;
    noted.args.windows = g_windows[KIT_SEARCH_BLOCK];
    for (uint16_t target = 0; target < EV_MAX_SYSTEMS; target++) {
        memset(&noted.targets[target].cursor, 0, sizeof noted.targets[target].cursor);
    }
    plain = noted;
    for (uint16_t target = 0; result == EVLINK_OK && target < evplan_system_count(host->links.args.plan); target++) {
        result = same_waiting(&noted, &plain, target);
    }
    return result;
}

evlink_rc kit_write_open(kit_host *host) {
    evlink_rc result = evlink_begin(&host->links);
    uint32_t bytes;
    if (result != EVLINK_OK) return result;
    bytes = evlink_body(&host->links, g_body, sizeof g_body);
    if (bytes == 0) return EVLINK_ARG;
    kit_group_begin(host);
    if (!kit_group_body(host, RAWFILE_OPEN, g_body, bytes)) return EVLINK_ARG;
    return kit_group_commit(host) == RAWFILE_OK ? finds_what_a_full_search_finds(host) : EVLINK_IO;
}

evlink_rc evlink_kit_open(kit_host *host, const evplan *plan) {
    evlink_rc result = evlink_kit_walk(host, plan, false);
    if (result != EVLINK_OK) return result;
    return kit_write_open(host);
}

evlink_rc link_kit_replay(kit_host *host, const evplan *plan) {
    return evlink_kit_walk(host, plan, true);
}

rawfile_rc kit_create_import(kit_host *host) {
    rawfile_open_args args = kit_args(&host->guard, kit_visit, host, false);
    rawfile_opened opened;
    kit_reset(host, false, true);
    args.import = true;
    return rawfile_open(&host->file, &args, &opened);
}

rawfile_rc kit_end_import(kit_host *host, uint16_t systems) {
    unsigned char body[8 + 8 * EV_MAX_SYSTEMS];
    uint16_t system;
    memset(body, 0, sizeof body);
    body[0] = testfit_u8(systems);
    body[2] = 2;
    for (system = 0; system < systems && system < EV_MAX_SYSTEMS; system++) {
        body[8 + 8 * system] = testfit_u8(host->next_seq[system] - 1u);
    }
    kit_group_begin(host);
    if (!kit_group_body(host, RAWFILE_IMPORT, body, 8u + 8u * systems)) return RAWFILE_ARG;
    return kit_group_commit(host);
}

typedef struct kit_collect {
    kit_record *records;
    uint32_t cap;
    uint32_t count;
} kit_collect;

static uint16_t refusal_origin_of(const rawfile_record *record) {
    if (record->type != RAWFILE_EVENT || record->head.kind != EV_KIND_STEP_REFUSED || record->head.len < 26) return 0;
    return (record->payload[24] | (record->payload[25] << 8)) & UINT16_MAX;
}

static bool collect_visit(void *context, const rawfile_record *record) {
    kit_collect *collect = context;
    if (collect->count >= collect->cap) return false;
    collect->records[collect->count] = (kit_record){record->type, record->system, record->head.kind,
                                                    refusal_origin_of(record), record->size, record->head.seq,
                                                    record->offset, record->group, record->origin,
                                                    record->head.time_us};
    collect->count++;
    return true;
}

uint32_t evlink_kit_records(kit_record *records, uint32_t cap) {
    static rawfile file;
    rawfile_guard guard = {false};
    kit_collect collect = {records, cap, 0};
    rawfile_open_args args = kit_args(&guard, collect_visit, &collect, true);
    rawfile_opened opened;
    if (rawfile_open(&file, &args, &opened) != RAWFILE_OK) return UINT32_MAX;
    return collect.count;
}
