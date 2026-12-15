#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/blobs/src/blobs_internal.h"

typedef struct mend_run {
    blobs *store;
    const blobs_wanted *wanted;
    uint64_t starts;
    uint32_t next;
    uint32_t used;
    bool open;
    bool found;
    uint8_t reserved[6];
} mend_run;

static bool held(blobs *store, const blobs_wanted *wanted) {
    uint32_t bytes = 0;
    const unsigned char *window = blobs_window(store, wanted->hash, &bytes);
    return window != NULL && bytes == wanted->bytes;
}

static bool part_of(const mend_run *run, const rawfile_record *record, io_blob_part *part) {
    bool is_close = false;
    uint16_t system = run->wanted->system;
    if (record->type != RAWFILE_EVENT || record->system != (uint32_t)system + 1u) return false;
    if (record->head.len < IO_BLOB_PART_BYTES) return false;
    if (blobs_row_taking(run->store, system, record->head.kind, &is_close) == BLOBS_NO_ROW || is_close) return false;
    memcpy(part, record->payload, sizeof *part);
    return part->stream == run->wanted->stream && record->head.len == IO_BLOB_PART_BYTES + part->bytes;
}

static bool fits(const mend_run *run, const io_blob_part *part) {
    if (!run->open || part->starts != run->starts || part->index != run->next) return false;
    return part->bytes <= run->wanted->bytes - run->used;
}

static void take_part(mend_run *run, const io_blob_part *part, const unsigned char *content) {
    if (part->index == 0) {
        run->open = true;
        run->starts = part->starts;
        run->next = 0;
        run->used = 0;
    }
    if (!fits(run, part)) {
        run->open = false;
        return;
    }
    memcpy(run->store->work + run->used, content, part->bytes);
    run->used += part->bytes;
    run->next++;
}

static bool visit_part(void *context, const rawfile_record *record) {
    mend_run *run = context;
    io_blob_part part;
    unsigned char digest[IO_HASH_BYTES];
    if (!part_of(run, record, &part)) return true;
    take_part(run, &part, record->payload + IO_BLOB_PART_BYTES);
    if (!run->open || run->used != run->wanted->bytes) return true;
    run->open = false;
    run->found = blobs_hash(run->store->work, run->used, digest) && memcmp(digest, run->wanted->hash, IO_HASH_BYTES) == 0;
    return !run->found;
}

blobs_mend_rc blobs_mend(blobs *store, const blobs_wanted *wanted) {
    mend_run run;
    if (store == NULL || wanted == NULL || !store->ready) return BLOBS_LOST;
    if (wanted->bytes == 0 || wanted->bytes > BLOBS_BYTES_MAX) return BLOBS_LOST;
    if (held(store, wanted)) return BLOBS_HELD;
    memset(&run, 0, sizeof run);
    run.store = store;
    run.wanted = wanted;
    if (evhost_scan(store->config.host, visit_part, &run) != EVHOST_OK || !run.found) return BLOBS_LOST;
    return blobs_keep(store, store->work, run.used, wanted->hash) ? BLOBS_MENDED : BLOBS_LOST;
}
