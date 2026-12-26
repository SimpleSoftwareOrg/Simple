#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/outindex/src/outindex_parts.h"

enum { HALF_WORD = 32 };

static const uint64_t low_half = UINT32_MAX;

static outindex_slot slot_of(const outindex *index, uint32_t number) {
    const outindex_row *row = &index->rows[1u + number];
    return (outindex_slot){.project = row->first,
                           .engine = row->name,
                           .tree = row->digest,
                           .modes = row->third & low_half,
                           .trust_group = row->third >> HALF_WORD,
                           .used_s = row->second};
}

static outindex_rc try_lock(outindex *index, ports_lock_t lock, uint32_t number) {
    char name[OUTINDEX_NAME_BYTES];
    return outindex_lock(index, lock, outindex_name(name, "slot", number), 0);
}

static outindex_rc look_at(outindex *index, uint32_t number, outindex_slot *slot) {
    const outindex_rc said = try_lock(index, index->ports.probe_lock, number);
    if (said != OUTINDEX_OK && said != OUTINDEX_BUSY) return said;
    outindex_unlock(index->ports.probe_lock);
    *slot = slot_of(index, number);
    slot->busy = said == OUTINDEX_BUSY;
    return OUTINDEX_OK;
}

outindex_rc outindex_slots(outindex *index, outindex_slot slots[OUTINDEX_SLOTS]) {
    outindex_visit visit = outindex_enter(index);
    for (uint32_t number = 0; number < OUTINDEX_SLOTS && visit.said == OUTINDEX_OK; number++) visit.said = look_at(index, number, &slots[number]);
    return outindex_leave(index, visit);
}

static outindex_rc take(outindex *index, uint32_t number, outindex_slot *slot) {
    const outindex_rc said = try_lock(index, index->ports.slot_lock, number);
    if (said != OUTINDEX_OK) return said == OUTINDEX_BUSY ? OUTINDEX_TAKEN : said;
    index->slot = number;
    *slot = slot_of(index, number);
    return OUTINDEX_OK;
}

outindex_rc outindex_slot_take(outindex *index, uint32_t number, outindex_slot *slot) {
    if (!index->ready || number >= OUTINDEX_SLOTS || index->slot != OUTINDEX_SLOTS) return OUTINDEX_ARGUMENT;
    outindex_visit visit = outindex_enter(index);
    if (visit.said == OUTINDEX_OK) visit.said = take(index, number, slot);
    return outindex_leave(index, visit);
}

outindex_rc outindex_slot_write(outindex *index, const outindex_slot *slot) {
    if (!index->ready || index->slot == OUTINDEX_SLOTS) return OUTINDEX_ARGUMENT;
    const outindex_row row = {.kind = OUTINDEX_SLOT,
                              .number = index->slot,
                              .first = slot->project,
                              .second = slot->used_s,
                              .third = ((uint64_t)slot->trust_group << HALF_WORD) | slot->modes,
                              .name = slot->engine,
                              .digest = slot->tree};
    outindex_visit visit = outindex_enter(index);
    if (visit.said == OUTINDEX_OK) visit.said = outindex_push(index, row);
    if (visit.said == OUTINDEX_OK) visit.said = outindex_flush(index);
    return outindex_leave(index, visit);
}

outindex_rc outindex_slot_leave(outindex *index) {
    if (!index->ready || index->slot == OUTINDEX_SLOTS) return OUTINDEX_ARGUMENT;
    outindex_unlock(index->ports.slot_lock);
    index->slot = OUTINDEX_SLOTS;
    return OUTINDEX_OK;
}
