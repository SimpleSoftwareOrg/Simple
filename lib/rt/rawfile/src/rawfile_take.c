#include <stdint.h>

#include "lib/rt/rawfile/src/rawfile_internal.h"

typedef struct taken_group {
    uint32_t bytes;
    uint32_t records;
    rawfile_commit_fields commit;
} taken_group;

rawfile_rc rawfile_begin_copy(ports_kfs_t files, core_str_t name, const unsigned char *header, uint32_t count) {
    uint32_t group_max = 0;
    uint64_t value = 0;
    size_t size = 0;
    ports_kfs_err_t err;
    if (files.ops == NULL || !rawfile_name_fits(name) || header == NULL || count != RAWFILE_HEADER_BYTES) return RAWFILE_ARG;
    if (!rawfile_header_check(header, &group_max, &value)) return RAWFILE_DAMAGED;
    err = files.ops->read_all(files.ctx, name, (ports_room_t){NULL, 0}, &size);
    if (err == PORTS_KFS_OK || err == PORTS_KFS_E_TOO_BIG) return RAWFILE_ARG;
    if (err != PORTS_KFS_E_NOT_FOUND) return rawfile_rc_of(err);
    return rawfile_rc_of(files.ops->replace(files.ctx, name, (ports_bytes_t){header, RAWFILE_HEADER_BYTES}, RAWFILE_FILE_MODE));
}

static rawfile_rc take_checks(const rawfile *file, const unsigned char *bytes) {
    if (file == NULL) return RAWFILE_ARG;
    if (!file->open || file->read_only) return RAWFILE_CLOSED;
    return rawfile_aligned(bytes) ? RAWFILE_OK : RAWFILE_ARG;
}

static bool read_group(const unsigned char *bytes, uint32_t left, taken_group *group) {
    rawfile_record record;
    group->bytes = 0;
    group->records = 0;
    while (rawfile_parse(bytes + group->bytes, left - group->bytes, group->bytes, &record)) {
        if (record.type == RAWFILE_COMMIT) {
            group->commit = rawfile_commit_of(&record);
            return group->commit.group_bytes == group->bytes && group->commit.records == group->records;
        }
        group->bytes += record.size;
        group->records++;
    }
    return false;
}

static rawfile_rc check_groups(const rawfile *file, const unsigned char *bytes, uint32_t count) {
    uint64_t number = file->next_group;
    uint32_t position = 0;
    taken_group group;
    while (position < count) {
        if (!read_group(bytes + position, count - position, &group)) return RAWFILE_DAMAGED;
        if (group.commit.file_value != file->value || group.commit.group_number != number) return RAWFILE_REFUSED;
        if (group.bytes > file->group_max) return RAWFILE_DAMAGED;
        position += group.bytes + RAWFILE_COMMIT_BYTES;
        number++;
    }
    return RAWFILE_OK;
}

static rawfile_rc write_group(rawfile *file, const unsigned char *bytes, uint32_t group_bytes) {
    const ports_kfs_t *files = &file->files;
    ports_kfs_err_t err = files->ops->append_sync(files->ctx, file->name, bytes, group_bytes);
    if (err == PORTS_KFS_OK) err = files->ops->append_sync(files->ctx, file->name, bytes + group_bytes, RAWFILE_COMMIT_BYTES);
    if (err != PORTS_KFS_OK) return rawfile_commit_failed(file, err);
    file->synced_end += (uint64_t)group_bytes + RAWFILE_COMMIT_BYTES;
    file->next_group++;
    return RAWFILE_OK;
}

rawfile_rc rawfile_take(rawfile *file, const unsigned char *bytes, uint32_t count) {
    uint32_t position = 0;
    taken_group group;
    rawfile_rc result = take_checks(file, bytes);
    if (result == RAWFILE_OK) result = check_groups(file, bytes, count);
    while (result == RAWFILE_OK && position < count) {
        if (!read_group(bytes + position, count - position, &group)) return RAWFILE_DAMAGED;
        result = write_group(file, bytes + position, group.bytes);
        position += group.bytes + RAWFILE_COMMIT_BYTES;
    }
    return result;
}
