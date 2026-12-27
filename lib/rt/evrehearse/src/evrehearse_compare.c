#include "lib/rt/evrehearse/src/evrehearse_internal.h"

typedef struct compare_side {
    const unsigned char *bytes;
    uint32_t count;
    uint32_t next;
    rawfile_record record;
} compare_side;

static bool compare_next(compare_side *side) {
    if (side->next >= side->count) return false;
    if (!rawfile_parse(side->bytes + side->next, side->count - side->next, side->next, &side->record)) return false;
    side->next += side->record.size;
    return true;
}

static uint32_t compare_records(const rawfile_record *stored, const rawfile_record *made) {
    uint32_t least = stored->size < made->size ? stored->size : made->size;
    uint32_t place = EVREHEARSE_CRC_BYTES;
    while (place < least && stored->bytes[place] == made->bytes[place]) place++;
    return place < least || stored->size != made->size ? place : 0;
}

static evrehearse_why compare_reason(const evrehearse *run, evrehearse_why found) {
    if (run->made_refused && !run->stored_refused) return EVREHEARSE_REFUSES;
    if (run->stored_refused && !run->made_refused) return EVREHEARSE_TAKES;
    return found;
}

static evrehearse_why compare_walk(compare_side *stored, compare_side *made, evrehearse_place *place) {
    for (;;) {
        bool has_stored = compare_next(stored);
        bool has_made = compare_next(made);
        if (!has_stored && !has_made) return EVREHEARSE_SAME;
        if (!has_made) return EVREHEARSE_FEWER;
        if (!has_stored) return EVREHEARSE_MORE;
        place->byte = compare_records(&stored->record, &made->record);
        if (place->byte > 0) return EVREHEARSE_BYTES;
        place->record++;
    }
}

void evrehearse_compare(evrehearse *run) {
    evrehearse_place *place = &run->step.place;
    compare_side stored = {.bytes = run->step.stored, .count = run->step.stored_bytes};
    compare_side made = {.bytes = run->step.made, .count = run->step.made_bytes};
    evrehearse_why found;
    if (place->why == EVREHEARSE_NO_INPUT) return;
    found = compare_walk(&stored, &made, place);
    if (found == EVREHEARSE_SAME) place->record = 0;
    place->why = found == EVREHEARSE_SAME ? EVREHEARSE_SAME : compare_reason(run, found);
}
