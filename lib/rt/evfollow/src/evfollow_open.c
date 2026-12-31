#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/bytes.h"
#include "lib/rt/evfollow/src/evfollow_internal.h"

static const unsigned char evfollow_magic[EVFOLLOW_MAGIC_BYTES] = {'S', 'I', 'M', 'P', 'L', 'E', 'E', 'V'};

static bool name_fits(core_str_t name) {
    return name.ptr != NULL && name.len > 0 && name.len <= EVFOLLOW_MAX_NAME_BYTES;
}

static evfollow_rc open_checks(const evfollow_args *args) {
    rawfile_cursor probe;
    if (args->files.ops == NULL || !name_fits(args->name)) return EVFOLLOW_ARG;
    if (args->from != NULL && args->after != 0) return EVFOLLOW_ARG;
    if (args->buffer_bytes < EVFOLLOW_MIN_BUFFER_BYTES) return EVFOLLOW_ARG;
    if (!rawfile_cursor_init(&probe, args->buffer, args->buffer_bytes, 0)) return EVFOLLOW_ARG;
    return EVFOLLOW_OK;
}

static bool header_sizes_valid(const unsigned char *header) {
    uint32_t group_max = core_load_le32(header + EVFOLLOW_HEADER_GROUP_MAX_AT);
    if (core_load_le32(header + EVFOLLOW_HEADER_VERSION_AT) != RAWFILE_VERSION) return false;
    if (core_load_le32(header + EVFOLLOW_HEADER_SIZE_AT) != RAWFILE_HEADER_BYTES) return false;
    if (core_load_le32(header + EVFOLLOW_HEADER_FRAME_AT) != RAWFILE_FRAME_BYTES) return false;
    return group_max >= RAWFILE_MIN_GROUP_BYTES && group_max <= RAWFILE_MAX_GROUP_BYTES;
}

static bool header_valid(const unsigned char *header, uint32_t *group_max, uint64_t *file_value) {
    if (memcmp(header, evfollow_magic, sizeof evfollow_magic) != 0 || !header_sizes_valid(header)) return false;
    if (!evfollow_all_zero(header, EVFOLLOW_HEADER_ZERO_AT, EVFOLLOW_HEADER_CRC_AT)) return false;
    if (core_load_le32(header + EVFOLLOW_HEADER_CRC_AT) != rawfile_crc32c(header, EVFOLLOW_HEADER_CRC_AT)) {
        return false;
    }
    *group_max = core_load_le32(header + EVFOLLOW_HEADER_GROUP_MAX_AT);
    *file_value = core_load_le64(header + EVFOLLOW_HEADER_VALUE_AT);
    return true;
}

static evfollow_rc read_header(const evfollow_args *args, uint64_t file_size, uint32_t *group_max, uint64_t *value) {
    _Alignas(8) unsigned char header[RAWFILE_HEADER_BYTES];
    uint32_t got = 0;
    evfollow_read_ask ask = {0, header, RAWFILE_HEADER_BYTES, &got};
    evfollow_rc result;
    if (file_size < RAWFILE_HEADER_BYTES) return EVFOLLOW_CORRUPT;
    result = evfollow_read_some(args->files, args->name, &ask);
    if (result != EVFOLLOW_OK) return result;
    if (got != RAWFILE_HEADER_BYTES || !header_valid(header, group_max, value)) return EVFOLLOW_CORRUPT;
    if (args->buffer_bytes < (uint64_t)*group_max + RAWFILE_COMMIT_BYTES) return EVFOLLOW_ARG;
    return EVFOLLOW_OK;
}

static void init_follower(evfollow *follower, const evfollow_args *args, uint32_t group_max, uint64_t value) {
    follower->file.files = args->files;
    follower->file.name = args->name;
    follower->file.guard = NULL;
    follower->file.value = value;
    follower->file.synced_end = RAWFILE_HEADER_BYTES;
    follower->file.next_group = 1;
    follower->file.group_max = group_max;
    follower->file.read_only = true;
    follower->file.open = true;
    follower->buffer = args->buffer;
    follower->buffer_bytes = args->buffer_bytes;
    follower->place = args->from != NULL ? *args->from : evfollow_start_place();
    follower->window_at = follower->place.offset;
    follower->window_bytes = 0;
}

static evfollow_rc open_place(evfollow *follower, const evfollow_args *args, uint64_t file_size) {
    if (args->from != NULL) return evfollow_check_place(follower, args->from, file_size, EVFOLLOW_PLACE);
    if (args->after == 0) return EVFOLLOW_OK;
    follower->place.offset = args->after;
    return evfollow_find_place(follower, &follower->place, file_size, EVFOLLOW_PLACE);
}

static evfollow_rc open_finish(evfollow *follower, const evfollow_args *args, uint64_t file_size) {
    const evfollow_rc result = open_place(follower, args, file_size);
    if (result != EVFOLLOW_OK) {
        follower->file.open = false;
        return result;
    }
    follower->file.synced_end = follower->place.offset;
    follower->file.next_group = follower->place.group == UINT64_MAX ? UINT64_MAX : follower->place.group + 1u;
    follower->open = true;
    return EVFOLLOW_OK;
}

evfollow_rc evfollow_open(evfollow *follower, const evfollow_args *args) {
    uint64_t file_size = 0;
    uint32_t group_max = 0;
    uint64_t value = 0;
    evfollow_rc result;
    if (follower == NULL) return EVFOLLOW_ARG;
    memset(follower, 0, sizeof *follower);
    if (args == NULL) return EVFOLLOW_ARG;
    result = open_checks(args);
    if (result == EVFOLLOW_OK) result = evfollow_probe_size(args->files, args->name, &file_size);
    if (result == EVFOLLOW_OK) result = read_header(args, file_size, &group_max, &value);
    if (result != EVFOLLOW_OK) return result;
    init_follower(follower, args, group_max, value);
    return open_finish(follower, args, file_size);
}

void evfollow_close(evfollow *follower) {
    if (follower == NULL) return;
    follower->open = false;
    follower->file.open = false;
}

bool evfollow_is_open(const evfollow *follower) {
    return follower != NULL && follower->open;
}

evfollow_place evfollow_at(const evfollow *follower) {
    if (follower == NULL) return evfollow_start_place();
    return follower->place;
}

uint32_t evfollow_group_max(const evfollow *follower) {
    return follower == NULL ? 0 : follower->file.group_max;
}
