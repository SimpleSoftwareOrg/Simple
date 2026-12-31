#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/blobcopy/src/blobcopy_internal.h"
#include "lib/fmt/sha256/sha256.h"

static blobcopy_transfer *find_running(blobcopy *copy, const unsigned char digest[LISTFRAME_DIGEST_BYTES]) {
    for (uint32_t index = 0; index < BLOBCOPY_AT_ONCE; index++) {
        blobcopy_transfer *transfer = &copy->transfers[index];
        if (transfer->runs && memcmp(transfer->digest, digest, LISTFRAME_DIGEST_BYTES) == 0) return transfer;
    }
    return NULL;
}

static bool transfer_is_large(const blobcopy *copy, const blobcopy_transfer *transfer) {
    if (transfer->whole > BLOBCOPY_SMALL_BYTES) return true;
    for (uint32_t index = 0; index < BLOBCOPY_OPEN; index++) {
        const blobcopy_file *file = &copy->files[index];
        if (file->state == BLOBCOPY_FREE || file->folder != transfer->folder) continue;
        if (memcmp(file->digest, transfer->digest, LISTFRAME_DIGEST_BYTES) == 0) return file->bytes > BLOBCOPY_SMALL_BYTES;
    }
    return false;
}

static uint32_t count_running_large(const blobcopy *copy) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < BLOBCOPY_AT_ONCE; index++) {
        if (copy->transfers[index].runs && transfer_is_large(copy, &copy->transfers[index])) count++;
    }
    return count;
}

static blobcopy_transfer *free_transfer(blobcopy *copy) {
    for (uint32_t index = 0; index < BLOBCOPY_AT_ONCE; index++) {
        if (!copy->transfers[index].runs) return &copy->transfers[index];
    }
    return NULL;
}

static void stop_matching_file(blobcopy *copy, blobcopy_file *file, blobcopy_says what) {
    if (what == BLOBCOPY_SAYS_GONE) file->state = BLOBCOPY_GONE;
    if (what == BLOBCOPY_SAYS_TOO_LARGE) file->state = BLOBCOPY_TOO_LARGE;
    blobcopy_tell_once(copy, file, what);
    file->next_ms = UINT64_MAX;
}

static bool same_source(const blobcopy *copy, const blobcopy_file *file, uint32_t machine) {
    const blobcopy_list *list_row = blobcopy_list_of(copy, file->list);
    return list_row != NULL && list_row->source == machine;
}

static void blobcopy_stop(blobcopy *copy, blobcopy_transfer *transfer, blobcopy_says what) {
    transfer->runs = false;
    for (uint32_t index = 0; index < BLOBCOPY_OPEN; index++) {
        blobcopy_file *file = &copy->files[index];
        if (file->state == BLOBCOPY_FREE || file->folder != transfer->folder) continue;
        if (!same_source(copy, file, transfer->machine)) continue;
        if (memcmp(file->digest, transfer->digest, LISTFRAME_DIGEST_BYTES) == 0) stop_matching_file(copy, file, what);
    }
}

static bool blobcopy_resume(blobcopy *copy, blobcopy_transfer *transfer) {
    const ports_kfs_t parts = copy->config.parts;
    char name[BLOBCOPY_NAME_ROOM];
    const core_str_t part = blobcopy_name(name, transfer->digest);
    size_t size = 0;
    const ports_kfs_err_t said = parts.ops->read_all(parts.ctx, part, (ports_room_t){NULL, 0u}, &size);
    if (said == PORTS_KFS_E_NOT_FOUND || (said == PORTS_KFS_OK && size == 0u)) return true;
    if (said != PORTS_KFS_E_TOO_BIG) return false;
    transfer->have = (size - 1u) / LISTFRAME_PIECE_BYTES * LISTFRAME_PIECE_BYTES;
    return parts.ops->truncate(parts.ctx, part, transfer->have) == PORTS_KFS_OK;
}

void blobcopy_again(blobcopy *copy, uint64_t now_ms) {
    blobcopy_file *file = &copy->files[copy->again];
    bool there = false;
    copy->again = (copy->again + 1u) % BLOBCOPY_OPEN;
    if (file->state != BLOBCOPY_GONE && file->state != BLOBCOPY_MISSING) return;
    if (blobcopy_there(copy, file->folder, file->digest, &there) && there) {
        file->state = BLOBCOPY_FREE;
        return;
    }
    if (file->state == BLOBCOPY_GONE && now_ms >= file->next_ms) file->state = BLOBCOPY_WAITS;
}

static bool is_better(const blobcopy_file *candidate, const blobcopy_file *best) {
    if (best == NULL) return true;
    if (candidate->bytes != best->bytes) return candidate->bytes < best->bytes;
    return candidate->place < best->place;
}

static bool candidate_ok(const blobcopy *copy, const blobcopy_file *file, uint64_t now_ms, bool allow_large) {
    const blobcopy_list *list_row;
    if (file->state != BLOBCOPY_WAITS || file->next_ms > now_ms) return false;
    if (!allow_large && file->bytes > BLOBCOPY_SMALL_BYTES) return false;
    list_row = blobcopy_list_of(copy, file->list);
    return list_row != NULL && list_row->source != BLOBCOPY_HERE && list_row->source <= LISTFRAME_MACHINES;
}

static const blobcopy_file *pick_best(blobcopy *copy, uint64_t now_ms, bool allow_large) {
    const blobcopy_file *best = NULL;
    for (uint32_t index = 0; index < BLOBCOPY_OPEN; index++) {
        const blobcopy_file *file = &copy->files[index];
        if (!candidate_ok(copy, file, now_ms, allow_large)) continue;
        if (find_running(copy, file->digest) == NULL && is_better(file, best)) best = file;
    }
    return best;
}

void blobcopy_begin(blobcopy *copy, uint64_t now_ms) {
    blobcopy_transfer *transfer = free_transfer(copy);
    while (transfer != NULL) {
        const bool allow_large = count_running_large(copy) < BLOBCOPY_LARGE_AT_ONCE;
        const blobcopy_file *best = pick_best(copy, now_ms, allow_large);
        if (best == NULL) return;
        memset(transfer, 0, sizeof *transfer);
        transfer->list = best->list;
        transfer->machine = blobcopy_list_of(copy, best->list)->source;
        transfer->folder = best->folder;
        transfer->mode = best->mode;
        transfer->runs = true;
        transfer->due = true;
        memcpy(transfer->digest, best->digest, LISTFRAME_DIGEST_BYTES);
        if (!blobcopy_resume(copy, transfer)) blobcopy_stop(copy, transfer, BLOBCOPY_SAYS_DISK);
        transfer = free_transfer(copy);
    }
}

static bool send_ask(blobcopy *copy, const blobcopy_transfer *transfer) {
    uint32_t length = 0;
    memset(&copy->work, 0, sizeof copy->work);
    copy->work.kind = LISTFRAME_ASK;
    memcpy(copy->work.body.ask.digest, transfer->digest, LISTFRAME_DIGEST_BYTES);
    copy->work.body.ask.begin = transfer->have + transfer->held;
    if (listframe_write(copy->frame, &length, &copy->work) != LISTFRAME_OK) return false;
    return copy->config.ops->send(copy->config.context, transfer->machine, copy->frame, length);
}

void blobcopy_send_asks(blobcopy *copy, uint64_t now_ms, uint32_t *left) {
    for (uint32_t index = 0; index < BLOBCOPY_AT_ONCE && *left > 0u; index++) {
        blobcopy_transfer *transfer = &copy->transfers[index];
        bool timed_out = now_ms >= transfer->asked_ms && now_ms - transfer->asked_ms >= BLOBCOPY_AGAIN_MS;
        if (!transfer->runs || (!transfer->due && !timed_out)) continue;
        if (!send_ask(copy, transfer)) continue;
        transfer->due = false;
        transfer->asked_ms = now_ms;
        (*left)--;
    }
}

static bool blobcopy_flush(blobcopy *copy, blobcopy_transfer *transfer) {
    const ports_kfs_t parts = copy->config.parts;
    char name[BLOBCOPY_NAME_ROOM];
    const core_str_t part = blobcopy_name(name, transfer->digest);
    if (parts.ops->append_sync(parts.ctx, part, transfer->window, transfer->held) != PORTS_KFS_OK) return false;
    transfer->have += transfer->held;
    transfer->held = 0u;
    return true;
}

static void blobcopy_anew(blobcopy *copy, blobcopy_transfer *transfer) {
    const ports_kfs_t parts = copy->config.parts;
    char name[BLOBCOPY_NAME_ROOM];
    (void)parts.ops->remove(parts.ctx, blobcopy_name(name, transfer->digest));
    transfer->whole = 0u;
    transfer->have = 0u;
    transfer->held = 0u;
    transfer->tries++;
    if (transfer->tries >= BLOBCOPY_TRIES) {
        blobcopy_stop(copy, transfer, BLOBCOPY_SAYS_DIFFERS);
    } else {
        transfer->due = true;
    }
}

static void free_matching_files(blobcopy *copy, uint16_t folder, const unsigned char digest[LISTFRAME_DIGEST_BYTES]) {
    for (uint32_t index = 0; index < BLOBCOPY_OPEN; index++) {
        blobcopy_file *file = &copy->files[index];
        if (file->state != BLOBCOPY_FREE && file->folder == folder &&
            memcmp(file->digest, digest, LISTFRAME_DIGEST_BYTES) == 0) {
            file->state = BLOBCOPY_FREE;
        }
    }
}

static void blobcopy_keep(blobcopy *copy, blobcopy_transfer *transfer, const unsigned char *bytes, size_t size) {
    const ports_kfs_t folder = copy->folders[transfer->folder];
    const ports_kfs_t parts = copy->config.parts;
    char name[BLOBCOPY_NAME_ROOM];
    const core_str_t key = blobcopy_name(name, transfer->digest);
    if (folder.ops->replace(folder.ctx, key, (ports_bytes_t){bytes, size}, transfer->mode) != PORTS_KFS_OK) {
        blobcopy_stop(copy, transfer, BLOBCOPY_SAYS_DISK);
        return;
    }
    (void)parts.ops->remove(parts.ctx, key);
    free_matching_files(copy, transfer->folder, transfer->digest);
    transfer->runs = false;
}

static bool read_whole_parts(blobcopy *copy, blobcopy_transfer *transfer, size_t *size) {
    const ports_kfs_t parts = copy->config.parts;
    char name[BLOBCOPY_NAME_ROOM];
    const core_str_t part = blobcopy_name(name, transfer->digest);
    if (!blobcopy_flush(copy, transfer)) return false;
    if (parts.ops->read_all(parts.ctx, part, (ports_room_t){copy->config.room, copy->config.room_bytes}, size) != PORTS_KFS_OK) return false;
    return *size == transfer->whole;
}

static void blobcopy_finish(blobcopy *copy, blobcopy_transfer *transfer) {
    const unsigned char *bytes = transfer->window;
    unsigned char found[LISTFRAME_DIGEST_BYTES];
    size_t size = transfer->held;
    if (transfer->have > 0u) {
        if (!read_whole_parts(copy, transfer, &size)) {
            blobcopy_stop(copy, transfer, BLOBCOPY_SAYS_DISK);
            return;
        }
        bytes = copy->config.room;
    }
    if (!sha256_of(bytes, size, found) || memcmp(found, transfer->digest, LISTFRAME_DIGEST_BYTES) != 0) {
        blobcopy_anew(copy, transfer);
        return;
    }
    blobcopy_keep(copy, transfer, bytes, size);
}

static void blobcopy_add(blobcopy *copy, blobcopy_transfer *transfer, const listframe *frame) {
    memcpy(transfer->window + transfer->held, frame->bytes, frame->count);
    transfer->held += frame->count;
    transfer->due = true;
    if (transfer->have + transfer->held == transfer->whole) {
        blobcopy_finish(copy, transfer);
    } else if (BLOBCOPY_WINDOW_BYTES - transfer->held < LISTFRAME_PIECE_BYTES) {
        if (!blobcopy_flush(copy, transfer)) blobcopy_stop(copy, transfer, BLOBCOPY_SAYS_DISK);
    }
}

static void blobcopy_nothing(blobcopy *copy, blobcopy_transfer *transfer) {
    if (blobcopy_is_empty(transfer->digest)) {
        blobcopy_keep(copy, transfer, transfer->window, 0u);
    } else {
        blobcopy_stop(copy, transfer, BLOBCOPY_SAYS_GONE);
    }
}

void blobcopy_take(blobcopy *copy, uint32_t machine, const listframe *frame) {
    const listframe_part *part = &frame->body.part;
    blobcopy_transfer *transfer = find_running(copy, part->digest);
    uint64_t next;
    if (transfer == NULL || transfer->machine != machine) return;
    next = transfer->have + transfer->held;
    if (part->whole == 0u) {
        blobcopy_nothing(copy, transfer);
    } else if (part->whole > copy->config.room_bytes) {
        blobcopy_stop(copy, transfer, BLOBCOPY_SAYS_TOO_LARGE);
    } else if (next >= part->whole || (transfer->whole != 0u && transfer->whole != part->whole)) {
        blobcopy_anew(copy, transfer);
    } else if (part->begin == next) {
        transfer->whole = part->whole;
        blobcopy_add(copy, transfer, frame);
    }
}
