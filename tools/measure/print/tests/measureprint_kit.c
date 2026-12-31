#include "tools/measure/print/tests/measureprint_kit.h"

#include <stdlib.h>
#include <string.h>

#include "lib/sim/simfs/simfs.h"
#include "lib/sim/simrng/simrng.h"

enum {
    KIT_FILES = 16,
    KIT_DATA_BYTES = 1048576,
    KIT_STORE_BYTES = KIT_DATA_BYTES + 65536,
    KIT_OUT_BYTES = 524288,
    KIT_PAYLOAD_BYTES = 1024,
    KIT_GROUP_BYTES = RAWFILE_MIN_GROUP_BYTES + RAWFILE_COMMIT_BYTES,
    KIT_WINDOW_BYTES = RAWFILE_MIN_GROUP_BYTES + RAWFILE_COMMIT_BYTES,
    KIT_SEED = 7
};

static _Alignas(16) unsigned char kit_storage[KIT_STORE_BYTES];
static _Alignas(EV_ALIGN) unsigned char kit_group[KIT_GROUP_BYTES];
static _Alignas(EV_ALIGN) unsigned char kit_window[KIT_WINDOW_BYTES];
static unsigned char kit_payload[KIT_PAYLOAD_BYTES];
static unsigned char kit_bytes[KIT_DATA_BYTES];
static char kit_out[KIT_OUT_BYTES];
static char kit_name[RAWFILE_MAX_NAME_BYTES + 1];
static simfs_t kit_files;
static simrng_t kit_rng;
static rawfile kit_raw;
static rawfile_guard kit_guard;
static measureprint kit_print;
static int64_t kit_time_us;
static uint32_t kit_used;
static size_t kit_out_len;
static uint32_t kit_refuse_at;
static uint32_t kit_writes;

static void kit_require(bool holds) {
    if (!holds) abort();
}

static bool kit_visit(void *context, const rawfile_record *record) {
    (void)context;
    (void)record;
    return true;
}

static bool kit_capture(void *context, const char *text, size_t length) {
    (void)context;
    kit_writes++;
    if (kit_refuse_at != 0u && kit_writes == kit_refuse_at) return false;
    kit_require(length < sizeof kit_out - kit_out_len);
    memcpy(kit_out + kit_out_len, text, length);
    kit_out_len += length;
    kit_out[kit_out_len] = '\0';
    return true;
}

static void kit_close(void) {
    if (rawfile_is_open(&kit_raw)) rawfile_close(&kit_raw);
}

static uint16_t kit_kind(const ev_entry *entry) {
    for (uint16_t index = 0; index < measure_library.entry_count; index++) {
        if (measure_library.entries[index] == entry) return (uint16_t)(MEASUREFILE_FIRST_KIND + index);
    }
    abort();
}

static uint32_t kit_fill_tail(const ev_entry *entry) {
    uint32_t tail = 0;
    if (entry->tail == EV_TAIL_NONE) return 0;
    if (entry->tail == EV_TAIL_RECORDS) {
        uint8_t count = kit_payload[offsetof(measure_machine, count)];
        int64_t value = INT64_MAX;
        for (uint32_t index = 0; index < count; index++) {
            memcpy(kit_payload + entry->fixed_bytes + tail, &value, sizeof value);
            tail += sizeof value;
        }
        return tail;
    }
    for (uint32_t index = 0; index < entry->field_count; index++) {
        const ev_field *field = &entry->fields[index];
        if (field->role != EV_TAIL_PART) continue;
        memset(kit_payload + entry->fixed_bytes + tail, field->name[0], kit_payload[field->offset]);
        tail += kit_payload[field->offset];
    }
    return tail;
}

static void kit_reset(void) {
    kit_close();
    kit_require(simfs_storage_bytes(KIT_FILES, KIT_DATA_BYTES) <= sizeof kit_storage);
    kit_require(simfs_init(&kit_files, (simfs_storage){kit_storage, sizeof kit_storage}, KIT_FILES, KIT_DATA_BYTES));
    simrng_seed(&kit_rng, KIT_SEED);
    memcpy(kit_name, "m.raw", 6);
    kit_guard.poisoned = false;
    kit_time_us = 0;
    kit_used = 0;
    kit_out_len = 0;
    kit_out[0] = '\0';
    kit_refuse_at = 0;
    kit_writes = 0;
}

void measureprint_kit_begin(void) {
    rawfile_opened opened;
    rawfile_open_args args;
    kit_reset();
    args = (rawfile_open_args){
        .files = simfs_port(&kit_files),
        .random = simrng_port(&kit_rng),
        .name = core_str_from_cstr(kit_name),
        .guard = &kit_guard,
        .group_max = RAWFILE_MIN_GROUP_BYTES,
        .buffer = kit_window,
        .buffer_bytes = sizeof kit_window,
        .visit = kit_visit,
    };
    kit_require(rawfile_open(&kit_raw, &args, &opened) == RAWFILE_OK);
}

void measureprint_kit_time(int64_t time_us) {
    kit_time_us = time_us;
}

void measureprint_kit_put(uint16_t system, uint16_t kind, uint64_t number, ev_bytes payload) {
    rawfile_event event = {
        .system = system,
        .head = {.len = payload.len, .kind = kind, .seq = number, .time_us = kit_time_us},
    };
    unsigned char *place = kit_group + kit_used;
    uint32_t room = RAWFILE_MIN_GROUP_BYTES - kit_used;
    uint32_t size = rawfile_put_event(place, room, &event);
    kit_require(size != 0u && payload.len <= room);
    if (payload.len > 0u) memcpy(place + RAWFILE_EVENT_HEAD_AT + EV_HEAD_BYTES, payload.bytes, payload.len);
    kit_require(rawfile_seal(place, size));
    kit_used += size;
}

void measureprint_kit_add(const ev_entry *entry, uint64_t number, const void *fixed) {
    uint16_t system = entry == &measure_closed_entry ? MEASUREFILE_OWN : MEASUREFILE_SAID;
    uint32_t tail;
    memset(kit_payload, 0, sizeof kit_payload);
    memcpy(kit_payload, fixed, entry->fixed_bytes);
    tail = kit_fill_tail(entry);
    measureprint_kit_put(system, kit_kind(entry), number, (ev_bytes){kit_payload, entry->fixed_bytes + tail, 0});
}

void measureprint_kit_source(uint32_t source, uint64_t number, core_str_t label) {
    measure_source told = {.source = source, .machine = 3, .starts = 5};
    kit_require(label.len >= 1u && label.len <= MEASURE_LABEL_MOST);
    told.label_bytes = (uint8_t)label.len;
    memset(kit_payload, 0, sizeof told + label.len);
    memcpy(kit_payload, &told, sizeof told);
    memcpy(kit_payload + sizeof told, label.ptr, label.len);
    measureprint_kit_put(MEASUREFILE_SAID, kit_kind(&measure_source_entry), number,
                         (ev_bytes){kit_payload, (uint32_t)sizeof told + (uint32_t)label.len, 0});
}

void measureprint_kit_commit(void) {
    if (kit_used == 0u) return;
    kit_require(rawfile_commit(&kit_raw, kit_group, kit_used, sizeof kit_group) == RAWFILE_OK);
    kit_used = 0;
}

uint64_t measureprint_kit_size(void) {
    size_t size = 0;
    simfs_read read = {kit_bytes, sizeof kit_bytes, &size};
    kit_require(simfs_read_all(&kit_files, core_str_from_cstr(kit_name), &read) == PORTS_KFS_OK);
    return size;
}

void measureprint_kit_cut(uint64_t bytes) {
    kit_close();
    kit_require(simfs_truncate(&kit_files, core_str_from_cstr(kit_name), bytes) == PORTS_KFS_OK);
}

void measureprint_kit_flip(uint64_t place) {
    ports_kfs_t port = simfs_port(&kit_files);
    size_t size = 0;
    simfs_read read = {kit_bytes, sizeof kit_bytes, &size};
    kit_close();
    kit_require(simfs_read_all(&kit_files, core_str_from_cstr(kit_name), &read) == PORTS_KFS_OK);
    kit_require(place < size);
    kit_bytes[place] ^= 1u;
    kit_require(port.ops->replace(port.ctx, core_str_from_cstr(kit_name), (ports_bytes_t){kit_bytes, size}, RAWFILE_FILE_MODE) == PORTS_KFS_OK);
}

void measureprint_kit_refuse(uint32_t write) {
    kit_refuse_at = write;
    kit_writes = 0;
}

measureprint_rc measureprint_kit_run(const char *kind, uint64_t after) {
    measureprint_ask ask = {
        .files = simfs_port(&kit_files),
        .name = core_str_from_cstr(kit_name),
        .kind = core_str_from_cstr(kind),
        .after = after,
        .write = kit_capture,
    };
    kit_close();
    kit_out_len = 0;
    kit_out[0] = '\0';
    kit_writes = 0;
    return measureprint_run(&kit_print, &ask);
}

const char *measureprint_kit_text(void) {
    return kit_out;
}

ports_kfs_t measureprint_kit_folder(void) {
    return simfs_port(&kit_files);
}

ports_random_t measureprint_kit_random(void) {
    return simrng_port(&kit_rng);
}

void measureprint_kit_name(const char *name) {
    size_t length = strlen(name);
    kit_require(length <= RAWFILE_MAX_NAME_BYTES);
    memcpy(kit_name, name, length + 1u);
}
