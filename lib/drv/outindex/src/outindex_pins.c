#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/outindex/src/outindex_parts.h"

enum { HEAD_BYTES = offsetof(outindex_pinfile, digests), FILE_MODE = 0600 };

static const char pins_word[] = "pins";

static size_t bytes_of(uint64_t count) {
    return HEAD_BYTES + count * sizeof(outindex_digest);
}

static uint64_t sum_of(const outindex_pinfile *pins) {
    return outindex_sum(&pins->count, bytes_of(pins->count) - offsetof(outindex_pinfile, count));
}

static bool is_sound(const outindex_pinfile *pins, size_t bytes) {
    return bytes >= HEAD_BYTES && pins->count <= OUTINDEX_PINS && bytes == bytes_of(pins->count) && pins->sum == sum_of(pins);
}

static outindex_rc remove_file(const outindex *index, core_str_t name) {
    const ports_kfs_t files = index->ports.files;
    const ports_kfs_err_t said = files.ops->remove(files.ctx, name);
    return said == PORTS_KFS_E_NOT_FOUND ? OUTINDEX_OK : outindex_said(said);
}

static outindex_rc write_own(outindex *index) {
    const ports_kfs_t files = index->ports.files;
    char text[OUTINDEX_NAME_BYTES];
    const core_str_t name = outindex_name(text, pins_word, index->place);
    if (index->own.count == 0u) return remove_file(index, name);
    index->own.sum = sum_of(&index->own);
    return outindex_said(files.ops->replace(files.ctx, name, (ports_bytes_t){&index->own, bytes_of(index->own.count)}, FILE_MODE));
}

static outindex_rc find_place(outindex *index) {
    char text[OUTINDEX_NAME_BYTES];
    outindex_rc said = index->place == OUTINDEX_PLACES ? OUTINDEX_BUSY : OUTINDEX_OK;
    for (uint32_t place = 0; place < OUTINDEX_PLACES && said == OUTINDEX_BUSY; place++) {
        said = outindex_lock(index, index->ports.pins_lock, outindex_name(text, pins_word, place), 0);
        if (said == OUTINDEX_OK) index->place = place;
    }
    return said == OUTINDEX_BUSY ? OUTINDEX_FULL : said;
}

static outindex_rc pin(outindex *index, const outindex_digest *digests, size_t count) {
    const uint64_t before = index->own.count;
    outindex_rc said = find_place(index);
    if (said != OUTINDEX_OK) return said;
    memcpy(&index->own.digests[before], digests, count * sizeof *digests);
    index->own.count = before + count;
    said = write_own(index);
    if (said != OUTINDEX_OK) index->own.count = before;
    return said;
}

outindex_rc outindex_pin(outindex *index, const outindex_digest *digests, size_t count) {
    if (!index->ready) return OUTINDEX_ARGUMENT;
    if (count > OUTINDEX_PINS - index->own.count) return OUTINDEX_FULL;
    if (count == 0u) return OUTINDEX_OK;
    outindex_visit visit = outindex_enter(index);
    if (visit.said == OUTINDEX_OK) visit.said = pin(index, digests, count);
    return outindex_leave(index, visit);
}

static void unpin_one(outindex_pinfile *pins, const outindex_digest *digest) {
    uint64_t place = pins->count;
    while (place > 0u && memcmp(&pins->digests[place - 1u], digest, sizeof *digest) != 0) place--;
    if (place == 0u) return;
    pins->count--;
    pins->digests[place - 1u] = pins->digests[pins->count];
    pins->digests[pins->count] = *digest;
}

outindex_rc outindex_unpin(outindex *index, const outindex_digest *digests, size_t count) {
    if (!index->ready) return OUTINDEX_ARGUMENT;
    if (count == 0u || index->place == OUTINDEX_PLACES) return OUTINDEX_OK;
    const uint64_t before = index->own.count;
    outindex_visit visit = outindex_enter(index);
    if (visit.said != OUTINDEX_OK) return outindex_leave(index, visit);
    for (size_t number = 0; number < count; number++) unpin_one(&index->own, &digests[number]);
    visit.said = write_own(index);
    if (visit.said != OUTINDEX_OK) index->own.count = before;
    return outindex_leave(index, visit);
}

static outindex_rc read_pins(outindex *index, core_str_t name, outindex_pinned *pinned) {
    const ports_kfs_t files = index->ports.files;
    size_t bytes = 0;
    const ports_kfs_err_t read = files.ops->read_all(files.ctx, name, (ports_room_t){&index->other, sizeof index->other}, &bytes);
    if (read == PORTS_KFS_E_NOT_FOUND) return OUTINDEX_OK;
    const outindex_rc said = outindex_lock(index, index->ports.probe_lock, name, 0);
    if (said == OUTINDEX_OK) {
        const outindex_rc removed = remove_file(index, name);
        outindex_unlock(index->ports.probe_lock);
        return removed;
    }
    if (said != OUTINDEX_BUSY) return said;
    if (read != PORTS_KFS_OK || !is_sound(&index->other, bytes)) return OUTINDEX_DAMAGED;
    *pinned = (outindex_pinned){index->other.digests, index->other.count};
    return OUTINDEX_OK;
}

outindex_rc outindex_pins(outindex *index, uint32_t place, outindex_pinned *pinned) {
    char text[OUTINDEX_NAME_BYTES];
    *pinned = (outindex_pinned){NULL, 0};
    if (!index->ready || !index->held || place >= OUTINDEX_PLACES) return OUTINDEX_ARGUMENT;
    return read_pins(index, outindex_name(text, pins_word, place), pinned);
}
