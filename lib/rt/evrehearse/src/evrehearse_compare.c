#include "lib/rt/evrehearse/src/evrehearse_internal.h"

typedef enum { COMPARE_ALL = 0, COMPARE_FRESH, COMPARE_BESIDE, COMPARE_OTHERS } compare_part;

enum { COMPARE_KIND_BITS = 16 };
enum { COMPARED_MADE, COMPARED_STORED, COMPARED_SPARE };

typedef struct compare_side {
    const evrehearse *run;
    rawfile_record *record;
    rawfile_record *spare;
    const unsigned char *bytes;
    uint32_t count;
    uint32_t next;
    uint32_t records;
    compare_part part;
    bool ended;
} compare_side;

typedef struct compare_found {
    evrehearse_why why;
    uint32_t stored_record;
    uint32_t made_record;
    uint32_t byte;
} compare_found;

static compare_part compare_part_of(const evrehearse *run, const rawfile_record *record) {
    if (evrehearse_is_fresh(run, record)) return COMPARE_FRESH;
    return evrehearse_is_beside(run, record) ? COMPARE_BESIDE : COMPARE_OTHERS;
}

static bool compare_next(compare_side *side) {
    while (side->next < side->count) {
        if (!rawfile_parse(side->bytes + side->next, side->count - side->next, side->next, side->record)) break;
        side->next += side->record->size;
        side->records++;
        if (side->part == COMPARE_ALL || side->part == compare_part_of(side->run, side->record)) return true;
    }
    side->records++;
    side->ended = true;
    return false;
}

static uint64_t compare_cause(const compare_side *side) {
    uint64_t seq = side->record->head.cause;
    compare_side walk = {.run = side->run, .record = side->spare, .bytes = side->bytes, .count = side->count, .part = COMPARE_ALL};
    uint64_t before[COMPARE_OTHERS + 1] = {0};
    while (compare_next(&walk) && walk.record->head.seq < seq) before[compare_part_of(side->run, walk.record)]++;
    return before[compare_part_of(side->run, walk.record)] << COMPARE_KIND_BITS | walk.record->head.kind;
}

static bool compare_is_moved(const compare_side *stored, const compare_side *made, uint32_t place) {
    uint32_t cause_at = RAWFILE_EVENT_HEAD_AT + offsetof(ev_head, cause);
    if (stored->part == COMPARE_ALL || stored->record->type != RAWFILE_EVENT || made->record->type != RAWFILE_EVENT) return false;
    if (place < RAWFILE_EVENT_HEAD_AT + offsetof(ev_head, seq) || place >= cause_at + sizeof(uint64_t)) return false;
    return place < cause_at || compare_cause(stored) == compare_cause(made);
}

static uint32_t compare_records(const compare_side *stored, const compare_side *made) {
    uint32_t stored_size = stored->record->size;
    uint32_t least = stored_size < made->record->size ? stored_size : made->record->size;
    uint32_t place = EVREHEARSE_CRC_BYTES;
    while (place < least) {
        if (stored->record->bytes[place] != made->record->bytes[place] && !compare_is_moved(stored, made, place)) return place;
        place++;
    }
    return stored_size != made->record->size ? place : 0;
}

static compare_side compare_open(evrehearse *run, compare_part part, bool stored) {
    compare_side side = {.run = run, .record = &run->compared[COMPARED_MADE], .spare = &run->compared[COMPARED_SPARE], .part = part};
    side.bytes = run->step.made;
    side.count = run->step.made_bytes;
    if (!stored) return side;
    side.record = &run->compared[COMPARED_STORED];
    side.bytes = run->step.stored;
    side.count = run->step.stored_bytes;
    return side;
}

static evrehearse_why compare_pair(compare_side *stored, compare_side *made, uint32_t *byte) {
    bool has_stored = compare_next(stored);
    bool has_made = compare_next(made);
    if (has_stored && !has_made) return EVREHEARSE_FEWER;
    if (!has_stored && has_made) return EVREHEARSE_MORE;
    if (has_stored) *byte = compare_records(stored, made);
    return *byte > 0 ? EVREHEARSE_BYTES : EVREHEARSE_SAME;
}

static compare_found compare_walk(evrehearse *run, compare_part part) {
    compare_side stored = compare_open(run, part, true);
    compare_side made = compare_open(run, part, false);
    compare_found found = {.why = EVREHEARSE_SAME};
    while (found.why == EVREHEARSE_SAME) {
        found.why = compare_pair(&stored, &made, &found.byte);
        if (stored.ended && made.ended) return found;
    }
    found.stored_record = stored.records - 1u;
    found.made_record = made.records - 1u;
    return found;
}

static evrehearse_why compare_reason(const evrehearse *run, evrehearse_why found) {
    if (run->made_refused && !run->stored_refused) return EVREHEARSE_REFUSES;
    if (run->stored_refused && !run->made_refused) return EVREHEARSE_TAKES;
    return found;
}

static compare_found compare_step(evrehearse *run) {
    compare_found all = compare_walk(run, COMPARE_ALL);
    compare_found fresh;
    compare_found others;
    if (all.why == EVREHEARSE_SAME || run->config.kind_count == 0) return all;
    fresh = compare_walk(run, COMPARE_FRESH);
    if (fresh.why == EVREHEARSE_SAME && !run->waits) return all;
    others = compare_walk(run, COMPARE_OTHERS);
    if (others.why != EVREHEARSE_SAME) return others;
    if (fresh.why == EVREHEARSE_SAME) {
        all.why = EVREHEARSE_ONLY_BESIDE;
        return all;
    }
    fresh.why = EVREHEARSE_ONLY_FRESH;
    return fresh;
}

void evrehearse_compare(evrehearse *run) {
    evrehearse_place *place = &run->step.place;
    compare_found found;
    if (place->why == EVREHEARSE_NO_INPUT) return;
    found = compare_step(run);
    place->record = found.stored_record;
    place->made_record = found.made_record;
    place->byte = found.byte;
    place->why = found.why == EVREHEARSE_SAME ? EVREHEARSE_SAME : compare_reason(run, found.why);
    if (place->why != EVREHEARSE_ONLY_FRESH && place->why != EVREHEARSE_ONLY_BESIDE) return;
    place->beside = compare_walk(run, COMPARE_BESIDE).why == EVREHEARSE_SAME ? 0 : 1;
}
