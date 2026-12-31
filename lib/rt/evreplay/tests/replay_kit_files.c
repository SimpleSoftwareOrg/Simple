#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evreplay/tests/replay_kit.h"
#include "lib/sim/testfit/testfit.h"

enum { KIT_FILES = 4, KIT_DATA_CAP = 4 * KIT_FILE_MAX, KIT_STORE_BYTES = KIT_DATA_CAP + 65536, VERSION_AT = 6 };

static _Alignas(16) unsigned char store[KIT_STORE_BYTES];
static _Alignas(8) unsigned char copy[KIT_FILE_MAX];
static simfs_t files;

bool replay_kit_start(void) {
    if (simfs_storage_bytes(KIT_FILES, KIT_DATA_CAP) > KIT_STORE_BYTES) return false;
    return simfs_init(&files, (simfs_storage){store, sizeof store}, KIT_FILES, KIT_DATA_CAP);
}

simfs_t *replay_kit_fs(void) {
    return &files;
}

ports_kfs_t kit_port(void) {
    return simfs_port(&files);
}

core_str_t evreplay_kit_name(void) {
    return core_str_from_cstr("events");
}

static core_str_t mark_name(void) {
    return core_str_from_cstr("events.poisoned");
}

uint64_t replay_kit_file_size(void) {
    ports_kfs_t port = kit_port();
    size_t size = 0;
    ports_kfs_err_t err = port.ops->read_all(port.ctx, evreplay_kit_name(), (ports_room_t){NULL, 0}, &size);
    return err == PORTS_KFS_OK || err == PORTS_KFS_E_TOO_BIG ? size : 0;
}

bool kit_file_bytes(unsigned char *into, uint64_t cap, uint64_t *size) {
    ports_kfs_t port = kit_port();
    size_t got = 0;
    *size = replay_kit_file_size();
    if (*size > cap) return false;
    return port.ops->read_at(port.ctx, evreplay_kit_name(), (ports_kfs_window_t){0, into, (size_t)*size}, &got) == PORTS_KFS_OK && got == *size;
}

bool kit_file_replace(const unsigned char *bytes, uint64_t size) {
    ports_kfs_t port = kit_port();
    return port.ops->replace(port.ctx, evreplay_kit_name(), (ports_bytes_t){bytes, (size_t)size}, RAWFILE_FILE_MODE) == PORTS_KFS_OK;
}

bool kit_file_append(const unsigned char *bytes, uint64_t size) {
    ports_kfs_t port = kit_port();
    return port.ops->append_sync(port.ctx, evreplay_kit_name(), bytes, (size_t)size) == PORTS_KFS_OK;
}

bool kit_mark_poison(void) {
    ports_kfs_t port = kit_port();
    static const char content[] = "64\n";
    return port.ops->replace(port.ctx, mark_name(), (ports_bytes_t){content, sizeof content - 1u}, RAWFILE_FILE_MODE) == PORTS_KFS_OK;
}

bool kit_mark_exists(void) {
    ports_kfs_t port = kit_port();
    size_t size = 0;
    ports_kfs_err_t err = port.ops->read_all(port.ctx, mark_name(), (ports_room_t){NULL, 0}, &size);
    return err == PORTS_KFS_OK || err == PORTS_KFS_E_TOO_BIG;
}

static void seal_again(const rawfile_record *record, uint64_t changed) {
    const uint64_t place = changed - record->offset;
    const bool size_changed = place >= RAWFILE_SIZE_AT && place < RAWFILE_SIZE_AT + sizeof record->size;
    testfit_sure(rawfile_seal(copy + record->offset, record->size) || size_changed);
}

static bool change(uint64_t offset, unsigned char mask, bool reseal) {
    uint64_t size = 0;
    rawfile_record record;
    if (!kit_file_bytes(copy, sizeof copy, &size) || offset >= size) return false;
    copy[offset] ^= mask;
    if (reseal && kit_record_at(offset, 0, &record, NULL)) seal_again(&record, offset);
    return kit_file_replace(copy, size);
}

bool kit_seal_change(uint64_t offset, unsigned char mask) {
    return change(offset, mask, true);
}

bool kit_raw_change(uint64_t offset, unsigned char mask) {
    return change(offset, mask, false);
}

static unsigned char scan[KIT_FILE_MAX];

static bool scan_record(uint64_t place, uint64_t size, rawfile_record *record) {
    uint64_t available = size - place;
    if (available > UINT32_MAX) available = UINT32_MAX;
    return rawfile_parse(scan + place, testfit_u32(available), place, record);
}

bool kit_record_at(uint64_t wanted, uint32_t index, rawfile_record *record, uint64_t *count) {
    uint64_t size = 0;
    uint64_t place = RAWFILE_HEADER_BYTES;
    uint32_t seen = 0;
    if (!kit_file_bytes(scan, sizeof scan, &size)) return false;
    while (place < size && scan_record(place, size, record)) {
        if (count != NULL) *count = seen + 1u;
        if (wanted == UINT64_MAX ? seen == index : (wanted >= place && wanted < place + record->size)) return true;
        place += record->size;
        seen++;
    }
    return false;
}

bool kit_find_record(kit_wanted wanted, rawfile_record *record) {
    uint32_t index = 0;
    uint32_t found = 0;
    while (kit_record_at(UINT64_MAX, index, record, NULL)) {
        bool matches = record->type == wanted.type && record->system == wanted.system;
        bool body = wanted.type == RAWFILE_OPEN || wanted.type == RAWFILE_IMPORT;
        if (matches && (body || record->head.kind == wanted.kind)) {
            if (found == wanted.nth) return true;
            found++;
        }
        index++;
    }
    return false;
}

static uint32_t version_place(const rawfile_record *record) {
    uint32_t head_at = record->type == RAWFILE_RECEIVED ? RAWFILE_RECEIVED_HEAD_AT : RAWFILE_EVENT_HEAD_AT;
    return head_at + VERSION_AT;
}

bool replay_kit_put_versions(const uint16_t *versions, uint32_t count) {
    uint64_t size = 0;
    uint32_t numbered = 0;
    rawfile_record record;
    if (!kit_file_bytes(copy, sizeof copy, &size)) return false;
    for (uint32_t index = 0; kit_record_at(UINT64_MAX, index, &record, NULL); index++) {
        unsigned char *bytes = copy + record.offset;
        if (record.type != RAWFILE_EVENT && record.type != RAWFILE_RECEIVED) continue;
        memcpy(bytes + version_place(&record), &versions[numbered % count], sizeof *versions);
        if (!rawfile_seal(bytes, record.size)) return false;
        numbered++;
    }
    return numbered > 0 && kit_file_replace(copy, size);
}

ev_bytes kit_bytes(const void *bytes, uint32_t len) {
    ev_bytes data = {bytes, len, 0};
    return data;
}
