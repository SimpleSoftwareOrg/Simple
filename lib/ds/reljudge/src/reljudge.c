#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/ds/reljudge/reljudge.h"
#include "lib/ds/reljudge/src/reljudge_internal.h"

static uint32_t count_of(const reljudge_side *side, uint16_t kind) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < side->count; index++) count += side->records[index].kind == kind;
    return count;
}

static reljudge_difference counts_of(const reljudge_step *step, uint16_t kind) {
    return (reljudge_difference){.before = count_of(&step->before, kind), .after = count_of(&step->after, kind), .kind = kind};
}

static bool old_reads(const reljudge_book *book, uint16_t kind) {
    const reljudge_kind *known = reljudge_kind_of(book, kind);
    return known != NULL && known->old_reads;
}

static bool judge_added(reljudge_work *work, reljudge_difference *seen) {
    uint64_t declared = reljudge_rows_with(work->book, RELJUDGE_NEW, seen->kind);
    bool accepted = reljudge_rows_with(work->book, RELJUDGE_OLD_CANNOT_READ, seen->kind) != 0;
    seen->reason = RELJUDGE_UNREAD;
    if (!old_reads(work->book, seen->kind) && !accepted) return reljudge_note(work, seen, false);
    seen->reason = RELJUDGE_ADDED;
    if (seen->before != 0 || declared == 0) return reljudge_note(work, seen, false);
    work->answer.shown |= declared;
    return reljudge_note(work, seen, true);
}

static bool judge_unpaired(reljudge_work *work, const reljudge_record *before, const reljudge_record *after) {
    reljudge_difference seen = {0};
    if (after != NULL) {
        seen = counts_of(work->step, after->kind);
        if (seen.after > seen.before) return judge_added(work, &seen);
    }
    if (before != NULL) {
        seen = counts_of(work->step, before->kind);
        seen.reason = seen.before > seen.after ? RELJUDGE_MISSING : RELJUDGE_ORDER;
    }
    return reljudge_note(work, &seen, false);
}

static const reljudge_record *record_at(const reljudge_side *side, uint32_t index) {
    return index < side->count ? &side->records[index] : NULL;
}

static bool are_pair(const reljudge_record *before, const reljudge_record *after) {
    return before != NULL && after != NULL && before->kind == after->kind;
}

reljudge_answer reljudge_judge(const reljudge_book *book, const reljudge_step *step) {
    reljudge_work work = {.book = book, .step = step};
    const reljudge_record *before = record_at(&step->before, 0);
    uint32_t reached = 0;
    bool goes_on = true;
    for (uint32_t index = 0; goes_on && (before != NULL || index < step->after.count); index++) {
        const reljudge_record *after = record_at(&step->after, index);
        bool pair = are_pair(before, after);
        goes_on = pair ? reljudge_pair(&work, before, after) : judge_unpaired(&work, before, after);
        reached += pair;
        before = record_at(&step->before, reached);
    }
    if (work.answer.verdict != RELJUDGE_WRONG) return work.answer;
    work.answer.due = 0;
    work.answer.shown = 0;
    return work.answer;
}
