#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/bytes.h"
#include "lib/base/core/narrow.h"
#include "lib/drv/blobcopy/src/blobcopy_internal.h"

_Static_assert(BLOBCOPY_SIZE_BYTES == sizeof(uint64_t), "an event holds the size of a file as one number");

static bool row_matches(const blobcopy_row *row, const blobcopy_event *event) {
    return row->list == event->list && row->system == event->system && row->kind == event->kind;
}

static bool row_short(const blobcopy_row *row, uint32_t length) {
    if (length < (uint32_t)row->digest_at + LISTFRAME_DIGEST_BYTES) return true;
    return row->bytes_at != BLOBCOPY_NO_SIZE && length < (uint32_t)row->bytes_at + BLOBCOPY_SIZE_BYTES;
}

static bool file_already_open(const blobcopy *copy, const blobcopy_event *event, uint16_t folder, const unsigned char *digest) {
    for (uint32_t index = 0; index < BLOBCOPY_OPEN; index++) {
        const blobcopy_file *file = &copy->files[index];
        if (file->state == BLOBCOPY_FREE || file->list != event->list) continue;
        if (file->place != event->place || file->folder != folder) continue;
        if (memcmp(file->digest, digest, LISTFRAME_DIGEST_BYTES) == 0) return true;
    }
    return false;
}

static bool blobcopy_is_missing(const blobcopy_file *file) {
    if (file->state == BLOBCOPY_GONE || file->state == BLOBCOPY_MISSING || file->state == BLOBCOPY_TOO_LARGE) return true;
    return file->state == BLOBCOPY_WAITS && (file->told & BLOBCOPY_SAYS_GONE) != 0u;
}

static blobcopy_rc collect_rows(const blobcopy *copy, const blobcopy_event *event, uint16_t needed[BLOBCOPY_ROWS], uint32_t *need) {
    *need = 0u;
    for (uint32_t index = 0; index < copy->config.row_count; index++) {
        const blobcopy_row *row = &copy->rows[index];
        const unsigned char *digest;
        bool there = false;
        if (!row_matches(row, event)) continue;
        digest = event->bytes + row->digest_at;
        if (blobcopy_is_zero(digest) || file_already_open(copy, event, row->folder, digest)) continue;
        if (!blobcopy_there(copy, row->folder, digest, &there)) return BLOBCOPY_DISK;
        if (!there) {
            uint16_t row_index = 0;
            if (index >= BLOBCOPY_ROWS || !core_narrow_u16(index, &row_index)) return BLOBCOPY_ARGUMENT;
            needed[*need] = row_index;
            (*need)++;
        }
    }
    return BLOBCOPY_OK;
}

static blobcopy_rc check_fit(const blobcopy *copy, const blobcopy_event *event, bool *any_match) {
    *any_match = false;
    for (uint32_t index = 0; index < copy->config.row_count; index++) {
        const blobcopy_row *row = &copy->rows[index];
        if (!row_matches(row, event)) continue;
        *any_match = true;
        if (row_short(row, event->length)) return BLOBCOPY_SHORT;
    }
    return BLOBCOPY_OK;
}

static uint32_t count_free(const blobcopy *copy, bool *any_waits) {
    uint32_t free_slots = 0;
    *any_waits = false;
    for (uint32_t index = 0; index < BLOBCOPY_OPEN; index++) {
        if (copy->files[index].state == BLOBCOPY_FREE) free_slots++;
        if (copy->files[index].state == BLOBCOPY_WAITS) *any_waits = true;
    }
    return free_slots;
}

static blobcopy_file *claim_free(blobcopy *copy) {
    for (uint32_t index = 0; index < BLOBCOPY_OPEN; index++) {
        if (copy->files[index].state == BLOBCOPY_FREE) return &copy->files[index];
    }
    return NULL;
}

static void open_file(blobcopy *copy, const blobcopy_list *list_row, const blobcopy_event *event, const blobcopy_row *row) {
    blobcopy_file *file = claim_free(copy);
    if (file == NULL) return;
    memset(file, 0, sizeof *file);
    memcpy(file->digest, event->bytes + row->digest_at, LISTFRAME_DIGEST_BYTES);
    file->place = event->place;
    file->number = event->number;
    file->bytes = row->bytes_at == BLOBCOPY_NO_SIZE ? UINT64_MAX : core_load_le64(event->bytes + row->bytes_at);
    file->list = event->list;
    file->cluster = event->cluster;
    file->writer = event->writer;
    file->system = event->system;
    file->kind = event->kind;
    file->folder = row->folder;
    file->mode = row->mode;
    file->state = list_row->source == BLOBCOPY_HERE ? BLOBCOPY_MISSING : BLOBCOPY_WAITS;
    if (file->state == BLOBCOPY_MISSING) blobcopy_tell_once(copy, file, BLOBCOPY_SAYS_MISSING);
}

static bool look_ignored(const blobcopy *copy, const blobcopy_event *event) {
    if (copy->config.ops->made_again == NULL) return false;
    return copy->config.ops->made_again(copy->config.context, event->system, event->kind);
}

static blobcopy_rc commit_rows(blobcopy *copy, blobcopy_list *list_row, const blobcopy_event *event, uint32_t need) {
    bool any_waits = false;
    if (count_free(copy, &any_waits) >= need) return BLOBCOPY_OK;
    if (any_waits) return BLOBCOPY_LATER;
    if (list_row->above == 0u || event->place < list_row->above_place) list_row->above_place = event->place;
    list_row->above++;
    return BLOBCOPY_DISK;
}

static blobcopy_rc look_prepare(const blobcopy *copy, const blobcopy_event *event, uint16_t needed[BLOBCOPY_ROWS], uint32_t *need) {
    bool any_match = false;
    blobcopy_rc said = check_fit(copy, event, &any_match);
    if (!any_match || said != BLOBCOPY_OK) return said;
    return collect_rows(copy, event, needed, need);
}

static blobcopy_rc look_bad_input(blobcopy *copy, const blobcopy_event *event, blobcopy_list **list_row) {
    if (copy == NULL || event == NULL) return BLOBCOPY_ARGUMENT;
    *list_row = blobcopy_list_mut(copy, event->list);
    if (*list_row == NULL) return BLOBCOPY_ARGUMENT;
    if (event->bytes == NULL && event->length > 0u) return BLOBCOPY_ARGUMENT;
    return BLOBCOPY_OK;
}

static blobcopy_rc store_needed(blobcopy *copy, blobcopy_list *list_row, const blobcopy_event *event, const uint16_t needed[BLOBCOPY_ROWS]) {
    uint32_t need = needed[0];
    blobcopy_rc said = commit_rows(copy, list_row, event, need);
    if (said == BLOBCOPY_LATER) return BLOBCOPY_LATER;
    if (said == BLOBCOPY_DISK) return BLOBCOPY_OK;
    for (uint32_t index = 0; index < need; index++) open_file(copy, list_row, event, &copy->rows[needed[index + 1u]]);
    return BLOBCOPY_OK;
}

blobcopy_rc blobcopy_look(blobcopy *copy, const blobcopy_event *event) {
    blobcopy_list *list_row = NULL;
    uint16_t needed[BLOBCOPY_ROWS + 1u];
    uint32_t need = 0;
    blobcopy_rc said = look_bad_input(copy, event, &list_row);
    if (said != BLOBCOPY_OK) return said;
    if (look_ignored(copy, event)) return BLOBCOPY_OK;
    said = look_prepare(copy, event, needed + 1u, &need);
    if (said != BLOBCOPY_OK || need == 0u) return said;
    needed[0] = core_at_most_u16(need, BLOBCOPY_ROWS);
    return store_needed(copy, list_row, event, needed);
}

void blobcopy_passed(blobcopy *copy, uint32_t list, uint64_t place) {
    blobcopy_list *row = blobcopy_list_mut(copy, list);
    if (row != NULL && place > row->passed) row->passed = place;
}

static bool all_looked(const blobcopy *copy) {
    for (uint32_t index = 0; index < copy->config.list_count; index++) {
        if (!copy->lists[index].looked) return false;
    }
    return true;
}

void blobcopy_look_over(blobcopy *copy, uint32_t list) {
    blobcopy_list *row = blobcopy_list_mut(copy, list);
    bool was_all;
    if (row == NULL) return;
    was_all = all_looked(copy);
    row->looked = true;
    if (!was_all && all_looked(copy)) blobcopy_sweep_parts(copy);
}

static bool list_has_file(const blobcopy *copy, uint32_t list, uint16_t folder, const unsigned char *digest) {
    for (uint32_t index = 0; index < BLOBCOPY_OPEN; index++) {
        const blobcopy_file *file = &copy->files[index];
        if (file->state != BLOBCOPY_FREE && file->list == list && file->folder == folder &&
            memcmp(file->digest, digest, LISTFRAME_DIGEST_BYTES) == 0) {
            return true;
        }
    }
    return false;
}

void blobcopy_end_cut_transfers(blobcopy *copy, uint32_t list) {
    for (uint32_t index = 0; index < BLOBCOPY_AT_ONCE; index++) {
        blobcopy_transfer *transfer = &copy->transfers[index];
        if (transfer->runs && transfer->list == list && !list_has_file(copy, list, transfer->folder, transfer->digest)) {
            transfer->runs = false;
        }
    }
}

void blobcopy_cut(blobcopy *copy, uint32_t list, uint64_t place) {
    blobcopy_list *row = blobcopy_list_mut(copy, list);
    if (row == NULL) return;
    for (uint32_t index = 0; index < BLOBCOPY_OPEN; index++) {
        blobcopy_file *file = &copy->files[index];
        if (file->state != BLOBCOPY_FREE && file->list == list && file->place >= place) file->state = BLOBCOPY_FREE;
    }
    blobcopy_end_cut_transfers(copy, list);
    if (row->passed > place) row->passed = place;
    if (row->above > 0u && row->above_place >= place) {
        row->above = 0u;
        row->above_place = 0u;
    }
}

uint64_t blobcopy_complete(const blobcopy *copy, uint32_t list) {
    const blobcopy_list *row = blobcopy_list_of(copy, list);
    uint64_t place;
    if (row == NULL || !row->looked) return 0u;
    place = row->passed;
    if (row->above > 0u && row->above_place < place) place = row->above_place;
    for (uint32_t index = 0; index < BLOBCOPY_OPEN; index++) {
        const blobcopy_file *file = &copy->files[index];
        if (file->state != BLOBCOPY_FREE && file->list == list && file->place < place) place = file->place;
    }
    return place;
}

uint32_t blobcopy_missing(const blobcopy *copy, uint32_t list, blobcopy_file *files, uint32_t room) {
    const blobcopy_list *row = blobcopy_list_of(copy, list);
    uint32_t count = 0;
    if (row == NULL || !row->looked) return 0u;
    for (uint32_t index = 0; index < BLOBCOPY_OPEN; index++) {
        const blobcopy_file *file = &copy->files[index];
        if (file->state == BLOBCOPY_FREE || file->list != list || !blobcopy_is_missing(file)) continue;
        if (files != NULL && count < room) files[count] = *file;
        count++;
    }
    return count + row->above;
}

bool blobcopy_file_needed(const blobcopy *copy, const char *name, uint32_t name_len) {
    char hex[BLOBCOPY_NAME_ROOM];
    for (uint32_t index = 0; index < BLOBCOPY_OPEN; index++) {
        const blobcopy_file *file = &copy->files[index];
        if (file->state == BLOBCOPY_FREE) continue;
        if (core_str_eq(blobcopy_name(hex, file->digest), (core_str_t){name, name_len})) return true;
    }
    return false;
}
