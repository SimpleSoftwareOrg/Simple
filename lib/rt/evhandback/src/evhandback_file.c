#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/parse.h"
#include "lib/rt/evhandback/src/evhandback_internal.h"

static const char EVHANDBACK_POISON_SUFFIX[] = ".poisoned";

bool evhandback_same_name(core_str_t left, core_str_t right) {
    if (left.len != right.len) return false;
    if (left.len == 0) return true;
    return memcmp(left.ptr, right.ptr, left.len) == 0;
}

bool evhandback_is_poison_mark(core_str_t base, core_str_t candidate) {
    size_t suffix_len = sizeof EVHANDBACK_POISON_SUFFIX - 1u;
    if (candidate.len < suffix_len || candidate.len - suffix_len != base.len) return false;
    if (base.len > 0 && memcmp(candidate.ptr, base.ptr, base.len) != 0) return false;
    return memcmp(candidate.ptr + base.len, EVHANDBACK_POISON_SUFFIX, suffix_len) == 0;
}

static bool valid_name_byte(unsigned char byte) {
    if (byte == '/' || byte == CORE_ASCII_DELETE) return false;
    return byte >= ' ';
}

bool evhandback_valid_name(core_str_t name) {
    if (name.ptr == NULL || name.len == 0 || name.len > RAWFILE_MAX_NAME_BYTES) return false;
    if (name.ptr[0] == '.') return false;
    for (size_t index = 0; index < name.len; index++) {
        if (!valid_name_byte((unsigned char)name.ptr[index])) return false;
    }
    return true;
}

static evhandback_verdict probe_size(const evhandback_config *config, size_t *size) {
    ports_kfs_t files = config->source_files;
    ports_kfs_err_t result = files.ops->read_all(files.ctx, config->source_name, (ports_room_t){NULL, 0}, size);
    if (result == PORTS_KFS_OK || result == PORTS_KFS_E_TOO_BIG) return EVHANDBACK_CAN_GO_BACK;
    return EVHANDBACK_IO;
}

static evhandback_verdict copy_chunk(const evhandback_config *config, size_t offset, size_t remaining, size_t *copied) {
    ports_kfs_t source = config->source_files;
    ports_kfs_t work = config->work_files;
    size_t wanted = remaining > config->buffer_bytes ? config->buffer_bytes : remaining;
    size_t got = 0;
    if (source.ops->read_at(source.ctx, config->source_name, (ports_kfs_window_t){offset, config->buffer, wanted}, &got) != PORTS_KFS_OK) {
        return EVHANDBACK_IO;
    }
    if (got == 0 || got > wanted) return EVHANDBACK_IO;
    if (work.ops->append_sync(work.ctx, config->work_name, config->buffer, got) != PORTS_KFS_OK) {
        return EVHANDBACK_IO;
    }
    *copied = got;
    return EVHANDBACK_CAN_GO_BACK;
}

static evhandback_verdict copy_all_chunks(const evhandback_config *config, size_t total) {
    size_t offset = 0;
    while (offset < total) {
        size_t copied = 0;
        if (copy_chunk(config, offset, total - offset, &copied) != EVHANDBACK_CAN_GO_BACK) return EVHANDBACK_IO;
        offset += copied;
    }
    return EVHANDBACK_CAN_GO_BACK;
}

evhandback_verdict evhandback_copy_file(const evhandback_config *config, evhandback_report *report) {
    ports_kfs_t work = config->work_files;
    size_t total = 0;
    if (probe_size(config, &total) != EVHANDBACK_CAN_GO_BACK) {
        report->file_result = RAWFILE_IO;
        return EVHANDBACK_IO;
    }
    if (work.ops->replace(work.ctx, config->work_name, (ports_bytes_t){NULL, 0}, RAWFILE_FILE_MODE) != PORTS_KFS_OK) {
        report->file_result = RAWFILE_IO;
        return EVHANDBACK_IO;
    }
    if (copy_all_chunks(config, total) != EVHANDBACK_CAN_GO_BACK) {
        report->file_result = RAWFILE_IO;
        return EVHANDBACK_IO;
    }
    return EVHANDBACK_CAN_GO_BACK;
}
