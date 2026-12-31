#include <stdlib.h>
#include <string.h>

#include "tools/measure/file/tests/measurekit.h"

enum { KIT_FILES = 512, KIT_BYTES = 8388608 };

typedef struct kit_known {
    char name[PORTS_KFS_NAME_MAX + 1u];
    uint64_t size;
    uint32_t crc;
} kit_known;

static simfs_t kit_files;
static _Alignas(16) unsigned char kit_storage[KIT_FILES * 256 + KIT_BYTES + 4096];
static unsigned char kit_content[KIT_BYTES];
static ports_kfs_ops_t kit_ops;
static const ports_kfs_ops_t *kit_inner;
static uint64_t kit_left;
static bool kit_refused;
static uint32_t kit_removed;
static kit_known kit_before[KIT_FILES];
static uint32_t kit_before_count;
static ports_kfs_dirent_t kit_list[KIT_FILES];

static void require(bool holds) {
    if (!holds) abort();
}

static ports_kfs_err_t kit_free_bytes(void *context, uint64_t *bytes) {
    (void)context;
    *bytes = kit_left;
    return PORTS_KFS_OK;
}

static ports_kfs_err_t kit_truncate(void *context, core_str_t name, uint64_t size) {
    return kit_refused ? PORTS_KFS_E_IO : kit_inner->truncate(context, name, size);
}

static ports_kfs_err_t kit_remove(void *context, core_str_t name) {
    ports_kfs_err_t result = kit_inner->remove(context, name);
    size_t size = 0;
    bool gone = result == PORTS_KFS_E_IO && kit_inner->read_all(context, name, (ports_room_t){NULL, 0}, &size) == PORTS_KFS_E_NOT_FOUND;
    kit_removed += result == PORTS_KFS_OK || gone ? 1u : 0u;
    return result;
}

ports_kfs_t measurekit_folder(void) {
    ports_kfs_t port;
    require(simfs_init(&kit_files, (simfs_storage){kit_storage, sizeof kit_storage}, KIT_FILES, KIT_BYTES));
    port = simfs_port(&kit_files);
    kit_inner = port.ops;
    kit_ops = *port.ops;
    kit_ops.free_bytes = kit_free_bytes;
    kit_ops.truncate = kit_truncate;
    kit_ops.remove = kit_remove;
    kit_left = UINT64_MAX;
    kit_refused = false;
    kit_removed = 0;
    port.ops = &kit_ops;
    return port;
}

void measurekit_free(uint64_t bytes) {
    kit_left = bytes;
}

void measurekit_fault(simfs_fault_kind_t kind, uint64_t arg) {
    require(simfs_fault(&kit_files, &(simfs_fault_t){kind, arg}));
}

void measurekit_refuse_truncate(bool refused) {
    kit_refused = refused;
}

bool measurekit_is_dead(void) {
    uint64_t bytes = 0;
    return simfs_free_bytes(&kit_files, &bytes) != PORTS_KFS_OK;
}

void measurekit_revive(void) {
    require(simfs_revive(&kit_files));
}

uint32_t measurekit_removed(void) {
    return kit_removed;
}

void measurekit_put(const char *name, const char *text) {
    require(simfs_append_sync(&kit_files, core_str_from_cstr(name), text, strlen(text)) == PORTS_KFS_OK);
}

void measurekit_end(const char *name) {
    require(simfs_remove(&kit_files, core_str_from_cstr(name)) == PORTS_KFS_OK);
}

static bool content(const char *name, uint64_t *size, uint32_t *crc) {
    size_t bytes = 0;
    simfs_read read = {kit_content, sizeof kit_content, &bytes};
    if (simfs_read_all(&kit_files, core_str_from_cstr(name), &read) != PORTS_KFS_OK) return false;
    *size = bytes;
    *crc = rawfile_crc32c(kit_content, bytes);
    return true;
}

bool measurekit_has(const char *name) {
    uint64_t size;
    uint32_t crc;
    return content(name, &size, &crc);
}

uint32_t measurekit_names(void) {
    uint32_t count = 0;
    bool more = false;
    ports_kfs_page_t page = {kit_list, KIT_FILES, &count, &more};
    require(kit_inner->list(&kit_files, (core_str_t){NULL, 0}, page) == PORTS_KFS_OK && !more);
    return count;
}

void measurekit_remember(void) {
    kit_before_count = measurekit_names();
    for (uint32_t index = 0; index < kit_before_count; index++) {
        memcpy(kit_before[index].name, kit_list[index].name, sizeof kit_before[index].name);
        require(content(kit_before[index].name, &kit_before[index].size, &kit_before[index].crc));
    }
}

bool measurekit_unchanged(void) {
    for (uint32_t index = 0; index < kit_before_count; index++) {
        uint64_t size = 0;
        uint32_t crc = 0;
        if (!content(kit_before[index].name, &size, &crc) || size != kit_before[index].size || crc != kit_before[index].crc) return false;
    }
    return true;
}
