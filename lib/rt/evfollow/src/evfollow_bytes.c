#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evfollow/src/evfollow_internal.h"

uint32_t evfollow_load32(const unsigned char *bytes) {
    return (uint32_t)bytes[0] | ((uint32_t)bytes[1] << 8) | ((uint32_t)bytes[2] << 16) | ((uint32_t)bytes[3] << 24);
}

uint64_t evfollow_load64(const unsigned char *bytes) {
    return (uint64_t)evfollow_load32(bytes) | ((uint64_t)evfollow_load32(bytes + 4) << 32);
}

bool evfollow_all_zero(const unsigned char *bytes, uint32_t from, uint32_t until) {
    uint32_t index;
    for (index = from; index < until; index++) {
        if (bytes[index] != 0) return false;
    }
    return true;
}

evfollow_commit_fields evfollow_commit_of(const rawfile_record *record) {
    evfollow_commit_fields fields;
    fields.group_bytes = evfollow_load32(record->body + EVFOLLOW_COMMIT_BYTES_AT);
    fields.records = evfollow_load32(record->body + EVFOLLOW_COMMIT_RECORDS_AT);
    fields.group_number = evfollow_load64(record->body + EVFOLLOW_COMMIT_NUMBER_AT);
    fields.file_value = evfollow_load64(record->body + EVFOLLOW_COMMIT_VALUE_AT);
    return fields;
}

evfollow_rc evfollow_probe_size(ports_kfs_t files, core_str_t name, uint64_t *size) {
    size_t found = 0;
    ports_kfs_err_t result = files.ops->read_all(files.ctx, name, NULL, 0, &found);
    if (result == PORTS_KFS_E_NOT_FOUND) return EVFOLLOW_MISSING;
    if (result == PORTS_KFS_E_NAME) return EVFOLLOW_ARG;
    if (result != PORTS_KFS_OK && result != PORTS_KFS_E_TOO_BIG) return EVFOLLOW_IO;
    *size = found;
    return EVFOLLOW_OK;
}

static evfollow_rc read_once(ports_kfs_t files, core_str_t name, const evfollow_read_ask *ask) {
    size_t bytes = 0;
    ports_kfs_err_t result = files.ops->read_at(files.ctx, name, ask->offset, ask->into, ask->want, &bytes);
    if (result == PORTS_KFS_E_NOT_FOUND) return EVFOLLOW_MISSING;
    if (result == PORTS_KFS_E_NAME) return EVFOLLOW_ARG;
    if (result != PORTS_KFS_OK || bytes > ask->want) return EVFOLLOW_IO;
    *ask->got = bytes & UINT32_MAX;
    return EVFOLLOW_OK;
}

evfollow_rc evfollow_read_some(ports_kfs_t files, core_str_t name, const evfollow_read_ask *ask) {
    evfollow_rc result = EVFOLLOW_IO;
    uint32_t tries;
    for (tries = 0; tries < EVFOLLOW_READ_TRIES && result == EVFOLLOW_IO; tries++) result = read_once(files, name, ask);
    return result;
}
