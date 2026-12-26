#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/reljudge/reljudge.h"
#include "lib/ds/reljudge/src/reljudge_internal.h"

bool reljudge_note(reljudge_work *work, const reljudge_difference *seen, bool wanted) {
    if (wanted && work->answer.verdict != RELJUDGE_SAME) return true;
    work->answer.first = *seen;
    work->answer.verdict = wanted ? RELJUDGE_WANTED : RELJUDGE_WRONG;
    return wanted;
}

static bool settle(reljudge_work *work, const reljudge_spot *spot, const reljudge_difference *seen,
                   reljudge_wide difference) {
    reljudge_room room = reljudge_room_for(work, spot, difference);
    if (!room.may_stay) work->answer.due |= room.applied;
    if (seen->reason == RELJUDGE_NO_REASON) return true;
    work->answer.shown |= room.allowed;
    return reljudge_note(work, seen, room.allowed != 0);
}

static void find_byte(const reljudge_spot *spot, uint32_t width, reljudge_difference *seen) {
    const unsigned char *before = spot->before->bytes;
    const unsigned char *after = spot->after->bytes;
    uint32_t end = seen->offset + width;
    uint32_t place = seen->offset;
    while (place < end && before[place] == after[place]) place++;
    if (place == end) return;
    seen->reason = RELJUDGE_VALUE;
    seen->offset = place;
    seen->before = before[place];
    seen->after = after[place];
}

static bool judge_field(reljudge_work *work, const reljudge_spot *spot) {
    const reljudge_field *field = &spot->kind->fields[spot->field];
    reljudge_sort sort = reljudge_spot_sort(spot);
    reljudge_difference seen = {.kind = spot->kind->kind, .field = spot->field, .offset = spot->item_start + field->offset};
    reljudge_wide difference = 0;
    if (sort == RELJUDGE_TEXT || sort == RELJUDGE_BYTES) {
        find_byte(spot, field->width, &seen);
        return settle(work, spot, &seen, 0);
    }
    seen.before = reljudge_bits(spot->before->bytes + spot->item_start, field);
    seen.after = reljudge_bits(spot->after->bytes + spot->item_start, field);
    if (seen.before != seen.after) seen.reason = RELJUDGE_VALUE;
    difference = reljudge_number(seen.after, sort) - reljudge_number(seen.before, sort);
    return settle(work, spot, &seen, difference);
}

static bool judge_fields(reljudge_work *work, reljudge_spot *spot, uint32_t count) {
    uint32_t end = spot->field + count;
    bool goes_on = true;
    for (; goes_on && spot->field < end; spot->field++) goes_on = judge_field(work, spot);
    return goes_on;
}

static reljudge_difference lengths_of(const reljudge_spot *spot) {
    uint32_t fixed = spot->kind->fixed_bytes;
    return (reljudge_difference){.before = spot->before->length - fixed,
                                 .after = spot->after->length - fixed,
                                 .reason = RELJUDGE_LENGTH,
                                 .field = spot->kind->fixed_fields,
                                 .offset = fixed,
                                 .kind = spot->kind->kind};
}

static bool judge_text(reljudge_work *work, const reljudge_spot *spot) {
    reljudge_difference seen = lengths_of(spot);
    if (seen.before != seen.after) return settle(work, spot, &seen, 0);
    seen = (reljudge_difference){.kind = seen.kind, .field = seen.field, .offset = seen.offset};
    find_byte(spot, spot->before->length - spot->kind->fixed_bytes, &seen);
    return settle(work, spot, &seen, 0);
}

static bool judge_list(reljudge_work *work, reljudge_spot *spot) {
    const reljudge_kind *kind = spot->kind;
    reljudge_difference seen = lengths_of(spot);
    bool goes_on = true;
    if (seen.before != seen.after) return reljudge_note(work, &seen, false);
    for (uint32_t start = kind->fixed_bytes; goes_on && start < spot->before->length; start += kind->item_bytes) {
        spot->item_start = start;
        spot->field = kind->fixed_fields;
        goes_on = judge_fields(work, spot, kind->item_fields);
    }
    return goes_on;
}

static bool judge_misfit(reljudge_work *work, const reljudge_record *before, const reljudge_record *after) {
    reljudge_difference seen = {
        .before = before->length, .after = after->length, .reason = RELJUDGE_MISFIT, .kind = before->kind};
    if (before->length != after->length) return reljudge_note(work, &seen, false);
    if (before->length == 0 || memcmp(before->bytes, after->bytes, before->length) == 0) return true;
    return reljudge_note(work, &seen, false);
}

bool reljudge_pair(reljudge_work *work, const reljudge_record *before, const reljudge_record *after) {
    const reljudge_kind *kind = reljudge_kind_of(work->book, before->kind);
    reljudge_spot spot = {.kind = kind, .before = before, .after = after};
    if (kind == NULL || !reljudge_record_fits(kind, before) || !reljudge_record_fits(kind, after)) {
        return judge_misfit(work, before, after);
    }
    if (!judge_fields(work, &spot, kind->fixed_fields)) return false;
    if (kind->tail == RELJUDGE_TEXT_TAIL) return judge_text(work, &spot);
    return kind->tail != RELJUDGE_LIST_TAIL || judge_list(work, &spot);
}
