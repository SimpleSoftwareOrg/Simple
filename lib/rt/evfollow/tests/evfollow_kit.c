#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evfollow/tests/evfollow_kit.h"
#include "lib/sim/testfit/testfit.h"

enum { EVFOLLOW_KIT_STORE_BYTES = EVFOLLOW_KIT_DATA_CAP + 65536 };

static _Alignas(16) unsigned char g_store[EVFOLLOW_KIT_STORE_BYTES];
static _Alignas(8) unsigned char g_buffer[EVFOLLOW_KIT_BUFFER_BYTES];
static _Alignas(8) unsigned char g_writer_buffer[EVFOLLOW_KIT_BUFFER_BYTES];
static _Alignas(8) unsigned char g_group[EVFOLLOW_KIT_BUFFER_BYTES];
static _Alignas(8) unsigned char g_window[EVFOLLOW_ORIGIN_WINDOW_BYTES];
static simfs_t g_disk;
static simrng_t g_random;
static ports_kfs_t g_port;

bool evfollow_kit_start(uint64_t seed) {
    if (simfs_storage_bytes(EVFOLLOW_KIT_FILES, EVFOLLOW_KIT_DATA_CAP) > EVFOLLOW_KIT_STORE_BYTES) return false;
    simrng_seed(&g_random, seed);
    g_port = simfs_port(&g_disk);
    return simfs_init(&g_disk, (simfs_storage){g_store, sizeof g_store}, EVFOLLOW_KIT_FILES, EVFOLLOW_KIT_DATA_CAP);
}

void evfollow_kit_use(ports_kfs_t port) {
    g_port = port;
}

simfs_t *evfollow_kit_disk(void) {
    return &g_disk;
}

ports_kfs_t evfollow_kit_port(void) {
    return g_port;
}

ports_random_t evfollow_kit_random(void) {
    return simrng_port(&g_random);
}

core_str_t evfollow_kit_name(void) {
    return core_str_from_cstr("events");
}

unsigned char *evfollow_kit_buffer(void) {
    return g_buffer;
}

unsigned char *evfollow_kit_group(void) {
    return g_group;
}

unsigned char *evfollow_kit_window(void) {
    return g_window;
}

static rawfile_open_args open_args(rawfile_guard *guard, evfollow_visit visit) {
    rawfile_open_args args;
    memset(&args, 0, sizeof args);
    guard->poisoned = false;
    args.files = evfollow_kit_port();
    args.random = evfollow_kit_random();
    args.name = evfollow_kit_name();
    args.guard = guard;
    args.group_max = EVFOLLOW_KIT_GROUP_MAX;
    args.buffer = g_writer_buffer;
    args.buffer_bytes = sizeof g_writer_buffer;
    args.visit = visit.ops == NULL ? NULL : visit.ops->call;
    args.context = visit.context;
    return args;
}

bool evfollow_kit_open_writer(rawfile *writer, rawfile_guard *guard) {
    rawfile_open_args args = open_args(guard, evfollow_kit_visit(NULL));
    rawfile_opened opened;
    return rawfile_open(writer, &args, &opened) == RAWFILE_OK;
}

rawfile_rc evfollow_kit_read_whole(evfollow_visit visit, rawfile_opened *opened) {
    rawfile_guard guard;
    rawfile file;
    rawfile_open_args args = open_args(&guard, visit);
    args.read_only = true;
    return rawfile_open(&file, &args, opened);
}

bool evfollow_kit_same_lists(const evfollow_kit_list *first, const evfollow_kit_list *second) {
    uint32_t held = first->count < EVFOLLOW_KIT_MAX_SEEN ? first->count : EVFOLLOW_KIT_MAX_SEEN;
    if (first->count != second->count || first->payload_sum != second->payload_sum) return false;
    return memcmp(first->items, second->items, held * sizeof first->items[0]) == 0;
}

bool evfollow_kit_open_reader(evfollow *reader, const evfollow_place *from) {
    const evfollow_args args = {.files = evfollow_kit_port(), .name = evfollow_kit_name(), .buffer = g_buffer,
                                .buffer_bytes = sizeof g_buffer, .from = from};
    return evfollow_open(reader, &args) == EVFOLLOW_OK;
}

static const evfollow_visit_ops kit_visit_ops = {.call = evfollow_kit_record};

evfollow_visit evfollow_kit_visit(evfollow_kit_list *list) {
    evfollow_visit visit = {&kit_visit_ops, list};
    return visit;
}

static void save_item(evfollow_kit_seen *item, const rawfile_record *record) {
    uint32_t copy_bytes = record->head.len;
    if (copy_bytes > sizeof item->payload) copy_bytes = sizeof item->payload;
    memset(item, 0, sizeof *item);
    item->offset = record->offset;
    item->group = record->group;
    item->seq = record->head.seq;
    item->origin_seq = record->origin.seq;
    item->origin_offset = record->origin.offset;
    item->size = record->size;
    item->crc = record->crc;
    item->payload_length = record->head.len;
    item->system = record->system;
    item->origin_system = record->origin.system;
    item->type = record->type;
    if (record->payload != NULL && copy_bytes > 0) memcpy(item->payload, record->payload, copy_bytes);
}

bool evfollow_kit_record(void *context, const rawfile_record *record) {
    evfollow_kit_list *list = context;
    uint32_t index;
    if (list == NULL) return true;
    if (list->count < EVFOLLOW_KIT_MAX_SEEN) save_item(&list->items[list->count], record);
    if (record->payload != NULL) {
        for (index = 0; index < record->head.len; index++) list->payload_sum += record->payload[index];
    }
    list->count++;
    return list->refuse_at == 0 || list->count < list->refuse_at;
}

void evfollow_kit_fill_payload(unsigned char *into, uint64_t seq, uint32_t length) {
    uint32_t index;
    for (index = 0; index < length; index++) into[index] = testfit_low_u8((int64_t)(seq * 13u + index * 3u));
}

uint32_t evfollow_kit_put_event(unsigned char *where, uint32_t room, uint64_t seq, uint32_t length) {
    rawfile_event event;
    uint32_t made;
    memset(&event, 0, sizeof event);
    event.system = EVFOLLOW_KIT_SYSTEM;
    event.head.len = length;
    event.head.kind = EVFOLLOW_KIT_KIND;
    event.head.seq = seq;
    event.head.time_us = (int64_t)(seq * 1000u);
    made = rawfile_put_event(where, room, &event);
    if (made == 0) return 0;
    evfollow_kit_fill_payload(where + RAWFILE_EVENT_HEAD_AT + EV_HEAD_BYTES, seq, length);
    return rawfile_seal(where, made) ? made : 0;
}

uint32_t evfollow_kit_put_received(unsigned char *where, uint32_t room, const rawfile_origin *origin, uint32_t length) {
    rawfile_event event;
    uint32_t made;
    memset(&event, 0, sizeof event);
    event.system = EVFOLLOW_KIT_OTHER_SYSTEM;
    event.origin = origin;
    event.head.len = length;
    event.head.kind = EVFOLLOW_KIT_KIND;
    event.head.seq = 1;
    event.head.time_us = (int64_t)(origin->seq * 1000u);
    made = rawfile_put_event(where, room, &event);
    if (made == 0) return 0;
    evfollow_kit_fill_payload(where + RAWFILE_RECEIVED_HEAD_AT + EV_HEAD_BYTES, origin->seq, length);
    return rawfile_seal(where, made) ? made : 0;
}

bool evfollow_kit_commit_events(rawfile *writer, uint64_t first_seq, uint32_t count, uint32_t length) {
    uint32_t room = sizeof g_group;
    uint32_t used = 0;
    uint32_t index;
    uint32_t made;
    for (index = 0; index < count; index++) {
        made = evfollow_kit_put_event(g_group + used, room - used, first_seq + index, length);
        if (made == 0) return false;
        used += made;
    }
    return rawfile_commit(writer, g_group, used, sizeof g_group) == RAWFILE_OK;
}

bool evfollow_kit_append_raw(const unsigned char *bytes, uint32_t count) {
    ports_kfs_t port = evfollow_kit_port();
    return port.ops->append_sync(port.ctx, evfollow_kit_name(), bytes, count) == PORTS_KFS_OK;
}

bool evfollow_kit_truncate(uint64_t size) {
    ports_kfs_t port = evfollow_kit_port();
    return port.ops->truncate(port.ctx, evfollow_kit_name(), size) == PORTS_KFS_OK;
}

uint64_t evfollow_kit_size(void) {
    ports_kfs_t port = evfollow_kit_port();
    size_t found = 0;
    ports_kfs_err_t result = port.ops->read_all(port.ctx, evfollow_kit_name(), (ports_room_t){NULL, 0}, &found);
    return result == PORTS_KFS_OK || result == PORTS_KFS_E_TOO_BIG ? found : UINT64_MAX;
}

bool evfollow_kit_read_raw(uint64_t offset, unsigned char *into, uint32_t count) {
    ports_kfs_t port = evfollow_kit_port();
    size_t got = 0;
    return port.ops->read_at(port.ctx, evfollow_kit_name(), (ports_kfs_window_t){offset, into, count}, &got) == PORTS_KFS_OK && got == count;
}

bool evfollow_kit_replace_raw(const unsigned char *bytes, uint32_t count) {
    ports_kfs_t port = evfollow_kit_port();
    return port.ops->replace(port.ctx, evfollow_kit_name(), (ports_bytes_t){bytes, count}, RAWFILE_FILE_MODE) == PORTS_KFS_OK;
}

static void store32(unsigned char *where, uint32_t value) {
    uint32_t index;
    for (index = 0; index < 4; index++) where[index] = (value >> (index * 8u)) & 0xFFu;
}

static void store64(unsigned char *where, uint64_t value) {
    uint32_t index;
    for (index = 0; index < 8; index++) where[index] = (value >> (index * 8u)) & 0xFFu;
}

bool evfollow_kit_put_commit(unsigned char *where, const evfollow_kit_commit *fields) {
    memset(where, 0, RAWFILE_COMMIT_BYTES);
    store32(where + 4, RAWFILE_COMMIT_BYTES);
    where[10] = RAWFILE_COMMIT;
    store32(where + 16, fields->group_bytes);
    store32(where + 20, fields->records);
    store64(where + 24, fields->number);
    store64(where + 32, fields->value);
    return rawfile_seal(where, RAWFILE_COMMIT_BYTES);
}

bool evfollow_kit_file_value(uint64_t *value) {
    unsigned char raw[8];
    uint32_t index;
    if (!evfollow_kit_read_raw(24, raw, 8)) return false;
    *value = 0;
    for (index = 0; index < 8; index++) *value |= ((uint64_t)raw[index] << (index * 8u));
    return true;
}

static uint32_t load32(const unsigned char *bytes) {
    return (uint32_t)bytes[0] | ((uint32_t)bytes[1] << 8) | ((uint32_t)bytes[2] << 16) | ((uint32_t)bytes[3] << 24);
}

uint32_t evfollow_kit_group_crc(const unsigned char *group, uint32_t bytes) {
    unsigned char pair[8];
    uint32_t crc = 0;
    uint32_t position = 0;
    while (position < bytes) {
        store32(pair, crc);
        store32(pair + 4, load32(group + position));
        crc = rawfile_crc32c(pair, sizeof pair);
        position += load32(group + position + 4);
    }
    return crc;
}
