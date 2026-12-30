#include <stdint.h>

#include "lib/rt/rawfile/src/rawfile_internal.h"

static rawfile_rc aside_checks(const rawfile *file, uint64_t offset, rawfile_aside *aside) {
    if (file == NULL || aside == NULL) return RAWFILE_ARG;
    aside->records = 0;
    if (!file->open || file->read_only) return RAWFILE_CLOSED;
    if (!rawfile_aligned(aside->buffer)) return RAWFILE_ARG;
    if (aside->buffer_bytes < (uint64_t)file->group_max + RAWFILE_COMMIT_BYTES) return RAWFILE_ARG;
    return offset <= file->synced_end ? RAWFILE_OK : RAWFILE_PLACE;
}

static void walk_from(rawfile_walk_state *walk, uint64_t offset, uint64_t first) {
    walk->start = offset;
    walk->number = first - 1u;
    walk->window_at = offset;
    walk->window_bytes = 0;
}

static rawfile_rc pass_groups(rawfile_walk_state *walk, uint64_t *saved) {
    uint32_t group_bytes = 0;
    bool found = false;
    while (walk->start < walk->size) {
        uint64_t length;
        rawfile_rc result = rawfile_walk_find(walk, &group_bytes, &found);
        if (result != RAWFILE_OK) return result;
        if (!found) return RAWFILE_CORRUPT;
        length = (uint64_t)group_bytes + RAWFILE_COMMIT_BYTES;
        if (saved != NULL) {
            if (!rawfile_side_save(walk, rawfile_walk_bytes(walk), length)) return RAWFILE_UNSAVED;
            *saved += 1;
        }
        walk->start += length;
        walk->number++;
    }
    return RAWFILE_OK;
}

static rawfile_rc measure_groups(rawfile_walk_state *walk, uint64_t *first) {
    uint64_t offset = walk->start;
    uint32_t group_max = 0;
    uint64_t value = 0;
    rawfile_rc result = rawfile_read_header(walk, &group_max, &value);
    if (result == RAWFILE_OK) result = rawfile_walk_number(walk, first);
    if (result != RAWFILE_OK) return result;
    if (*first == 0) return RAWFILE_PLACE;
    walk->number = *first - 1u;
    result = pass_groups(walk, NULL);
    if (result == RAWFILE_CORRUPT && walk->start == offset) return RAWFILE_PLACE;
    if (result == RAWFILE_OK && walk->number + 1u != walk->file->next_group) return RAWFILE_CORRUPT;
    return result;
}

static rawfile_rc save_groups(rawfile_walk_state *walk, uint64_t offset, uint64_t first, uint64_t *saved) {
    uint64_t groups = walk->file->next_group - first;
    uint64_t length = walk->size - offset + (groups - 1u) * RAWFILE_CUT_HEAD_BYTES;
    uint64_t size = 0;
    if (!rawfile_side_has_room(walk, length, &size)) return RAWFILE_UNSAVED;
    walk_from(walk, offset, first);
    return pass_groups(walk, saved);
}

static rawfile_rc cut_groups(rawfile_walk_state *walk, uint64_t offset, uint64_t first) {
    rawfile *file = walk->file;
    rawfile_rc result;
    walk->start = offset;
    result = rawfile_cut_back(walk);
    file->open = result == RAWFILE_OK;
    file->synced_end = offset;
    file->next_group = first;
    return result;
}

rawfile_rc rawfile_set_aside(rawfile *file, uint64_t offset, rawfile_aside *aside) {
    uint64_t first = 0;
    rawfile_rc result = aside_checks(file, offset, aside);
    if (result != RAWFILE_OK || offset == file->synced_end) return result;
    rawfile_open_args args = {.files = file->files, .name = file->name, .guard = file->guard,
                              .buffer = aside->buffer, .buffer_bytes = aside->buffer_bytes};
    rawfile_walk_state walk = {.file = file, .args = &args, .size = file->synced_end, .start = offset, .window_at = offset};
    result = measure_groups(&walk, &first);
    if (result == RAWFILE_OK) result = save_groups(&walk, offset, first, &aside->records);
    return result == RAWFILE_OK ? cut_groups(&walk, offset, first) : result;
}
