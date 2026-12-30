#include "lib/ds/outbook/outbook.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/ds/outbook/src/outbook_internal.h"

enum { TEBIBYTE_BITS = 40 };

static const uint64_t most_bytes = UINT64_C(1) << TEBIBYTE_BITS;

void outbook_init(outbook *book, const outbook_memory *memory, const uint64_t limits[OUTBOOK_PLACES]) {
    *book = (outbook){.memory = *memory, .limits = {limits[OUTBOOK_MEMORY], limits[OUTBOOK_DISK]}};
    for (uint32_t link = memory->row_count; link != 0; link--) {
        *outbook_row_at(book, link) = (outbook_row){.bucket_after = book->free};
        book->free = link;
    }
}

static void touch(outbook *book, uint32_t link, uint64_t workspace, uint64_t now_s) {
    outbook_row *row = outbook_row_at(book, link);
    outbook_leave(book, link);
    if (now_s > row->used_s) row->used_s = now_s;
    if (row->workspace != workspace) row->workspace = 0;
    row->going = false;
    outbook_enter(book, link);
}

static void store(outbook *book, const outbook_output *output) {
    uint32_t link = book->free;
    outbook_row *row = outbook_row_at(book, link);
    book->free = row->bucket_after;
    row->digest = output->digest;
    row->size = output->size;
    row->used_s = output->used_s;
    row->workspace = output->workspace;
    row->place = output->place;
    book->held[row->place] += row->size;
    book->count++;
    outbook_enter_bucket(book, link);
    outbook_enter(book, link);
}

outbook_rc outbook_put(outbook *book, const outbook_output *output) {
    uint32_t link = outbook_link_of(book, &output->digest);
    if (link != 0) {
        if (outbook_row_at(book, link)->size != output->size) return OUTBOOK_OTHER_SIZE;
        touch(book, link, output->workspace, output->used_s);
        return OUTBOOK_KNOWN;
    }
    if (output->size > most_bytes) return OUTBOOK_TOO_LARGE;
    if (book->free == 0) return OUTBOOK_FULL;
    store(book, output);
    return OUTBOOK_ADDED;
}

bool outbook_use(outbook *book, const outbook_digest *digest, uint64_t workspace, uint64_t now_s) {
    uint32_t link = outbook_link_of(book, digest);
    if (link != 0) touch(book, link, workspace, now_s);
    return link != 0;
}

bool outbook_pin(outbook *book, const outbook_digest *digest) {
    uint32_t link = outbook_link_of(book, digest);
    if (link == 0 || outbook_row_at(book, link)->pins == UINT32_MAX) return false;
    outbook_leave(book, link);
    outbook_row_at(book, link)->pins++;
    return true;
}

bool outbook_unpin(outbook *book, const outbook_digest *digest) {
    uint32_t link = outbook_link_of(book, digest);
    if (link == 0 || outbook_row_at(book, link)->pins == 0) return false;
    outbook_row_at(book, link)->pins--;
    outbook_enter(book, link);
    return true;
}

static void mark_kept(outbook *book, const outbook_digest *keep, uint32_t keep_count, bool kept) {
    for (uint32_t index = 0; index < keep_count; index++) {
        uint32_t link = outbook_link_of(book, &keep[index]);
        if (link != 0) outbook_row_at(book, link)->kept = kept;
    }
}

static uint32_t mark_going(outbook *book, uint64_t workspace) {
    uint32_t marked = 0;
    for (uint32_t link = 1; link <= book->memory.row_count; link++) {
        outbook_row *row = outbook_row_at(book, link);
        if (row->workspace != workspace || row->kept || row->going) continue;
        outbook_leave(book, link);
        row->going = true;
        outbook_enter(book, link);
        marked++;
    }
    return marked;
}

uint32_t outbook_done(outbook *book, uint64_t workspace, const outbook_digest *keep, uint32_t keep_count) {
    uint32_t marked;
    if (workspace == 0) return 0;
    mark_kept(book, keep, keep_count, true);
    marked = mark_going(book, workspace);
    mark_kept(book, keep, keep_count, false);
    return marked;
}

void outbook_remove(outbook *book, uint32_t link) {
    outbook_row *row = outbook_row_at(book, link);
    outbook_leave(book, link);
    outbook_leave_bucket(book, link);
    book->held[row->place] -= row->size;
    book->count--;
    *row = (outbook_row){.bucket_first = row->bucket_first, .bucket_after = book->free};
    book->free = link;
}

bool outbook_lose(outbook *book, const outbook_digest *digest) {
    uint32_t link = outbook_link_of(book, digest);
    if (link != 0) outbook_remove(book, link);
    return link != 0;
}

const outbook_row *outbook_find(const outbook *book, const outbook_digest *digest) {
    uint32_t link = outbook_link_of(book, digest);
    return link == 0 ? NULL : outbook_row_at(book, link);
}
