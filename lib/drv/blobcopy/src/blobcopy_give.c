#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/drv/blobcopy/src/blobcopy_internal.h"

void blobcopy_queue_ask(blobcopy *copy, uint32_t machine, const listframe_ask *ask) {
    for (uint32_t index = 0; index < copy->asked_count; index++) {
        blobcopy_asked *entry = &copy->asked[index];
        if (entry->machine == machine && memcmp(entry->digest, ask->digest, LISTFRAME_DIGEST_BYTES) == 0) {
            entry->begin = ask->begin;
            return;
        }
    }
    if (copy->asked_count >= BLOBCOPY_ASKED) return;
    copy->asked[copy->asked_count].machine = machine;
    copy->asked[copy->asked_count].begin = ask->begin;
    memcpy(copy->asked[copy->asked_count].digest, ask->digest, LISTFRAME_DIGEST_BYTES);
    copy->asked_count++;
}

static bool find_file(const blobcopy *copy, const unsigned char digest[LISTFRAME_DIGEST_BYTES], uint16_t *folder, size_t *size) {
    for (uint32_t index = 0; index < copy->config.folder_count; index++) {
        bool there = false;
        if (!blobcopy_probe(copy->folders[index], digest, &there, size)) return false;
        if (there) {
            return core_narrow_u16(index, folder);
        }
    }
    return false;
}

static bool probe_any(const blobcopy *copy, const unsigned char digest[LISTFRAME_DIGEST_BYTES], bool *disk_error, size_t *size) {
    *disk_error = false;
    *size = 0u;
    for (uint32_t index = 0; index < copy->config.folder_count; index++) {
        bool there = false;
        if (!blobcopy_probe(copy->folders[index], digest, &there, size)) {
            *disk_error = true;
            return false;
        }
        if (there) return true;
    }
    return false;
}

static bool send_part_frame(blobcopy *copy, uint32_t machine, const listframe *answer) {
    uint32_t length = 0;
    if (listframe_write(copy->frame, &length, answer) != LISTFRAME_OK) return false;
    return copy->config.ops->send(copy->config.context, machine, copy->frame, length);
}

static bool build_found(blobcopy *copy, const blobcopy_asked *entry, size_t size, listframe *answer) {
    char name[BLOBCOPY_NAME_ROOM];
    const core_str_t key = blobcopy_name(name, entry->digest);
    uint16_t folder = 0;
    size_t got = 0;
    uint64_t begin = entry->begin >= size ? 0u : entry->begin;
    if (size == 0u) return true;
    if (!find_file(copy, entry->digest, &folder, &got)) return false;
    got = 0u;
    if (copy->folders[folder].ops->read_at(copy->folders[folder].ctx, key,
            (ports_kfs_window_t){begin, copy->piece, LISTFRAME_PIECE_BYTES}, &got) != PORTS_KFS_OK) {
        return false;
    }
    if (got == 0u || got > LISTFRAME_PIECE_BYTES || !core_narrow_u32(got, &answer->count)) return false;
    answer->bytes = copy->piece;
    answer->body.part.whole = size;
    answer->body.part.begin = begin;
    return true;
}

static bool answer_one(blobcopy *copy, const blobcopy_asked *entry, bool *sent) {
    bool disk_error = false;
    bool found;
    size_t size = 0;
    *sent = false;
    memset(&copy->work, 0, sizeof copy->work);
    copy->work.kind = LISTFRAME_PART;
    memcpy(copy->work.body.part.digest, entry->digest, LISTFRAME_DIGEST_BYTES);
    found = probe_any(copy, entry->digest, &disk_error, &size);
    if (disk_error) return true;
    if (found && !build_found(copy, entry, size, &copy->work)) return true;
    *sent = send_part_frame(copy, entry->machine, &copy->work);
    return *sent;
}

void blobcopy_answer_asks(blobcopy *copy, uint32_t *left) {
    uint32_t kept = 0;
    for (uint32_t index = 0; index < copy->asked_count; index++) {
        bool sent = false;
        bool drop = false;
        if (*left > 0u) {
            drop = answer_one(copy, &copy->asked[index], &sent);
            if (sent) (*left)--;
        }
        if (!drop) {
            copy->asked[kept] = copy->asked[index];
            kept++;
        }
    }
    copy->asked_count = kept;
}
