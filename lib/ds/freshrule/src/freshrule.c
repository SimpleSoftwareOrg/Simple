#include "lib/ds/freshrule/freshrule.h"

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/freshrule/src/freshrule_internal.h"

static bool same(const buildask_digest *left, const buildask_digest *right) {
    return memcmp(left->bytes, right->bytes, sizeof left->bytes) == 0;
}

static bool can_be_compared(const freshrule_night *night) {
    const freshrule_build *fresh = &night->fresh;
    const freshrule_build *stored = &night->stored;
    if (night->fresh_verdict != BUILDASK_GREEN && night->fresh_verdict != BUILDASK_RED) return false;
    return same(&fresh->tree, &stored->tree) && same(&fresh->engine, &stored->engine) && same(&fresh->image, &stored->image);
}

static freshrule_verdict verdict_of(const freshrule_night *night, const freshrule_result *result) {
    bool whole = result->compared > 0 && result->without_fresh == 0 && result->without_stored == 0;
    if (result->different == 0) return whole ? FRESHRULE_SAME : FRESHRULE_NOT_DONE;
    if (result->different > FRESHRULE_LISTED) return FRESHRULE_DIFFERS;
    if (result->unsteady == result->different) return FRESHRULE_UNSTEADY;
    return night->run_count < FRESHRULE_RUNS ? FRESHRULE_ASK_AGAIN : FRESHRULE_DIFFERS;
}

static uint64_t trusted_of(const freshrule_past *past, const freshrule_build *stored) {
    return same(&past->engine, &stored->engine) && same(&past->image, &stored->image) ? past->trusted : 0;
}

static uint64_t first_in_doubt(uint64_t trusted, uint64_t oldest) {
    uint64_t from = oldest <= trusted ? oldest : trusted + 1u;
    return from != 0 ? from : 1u;
}

static void move_on(const freshrule_night *night, freshrule_result *result) {
    freshrule_past *next = &result->next;
    uint64_t trusted = trusted_of(next, &night->stored);
    if (result->verdict == FRESHRULE_ASK_AGAIN) return;
    if (result->verdict == FRESHRULE_NOT_DONE) {
        if (next->nights_not_done < UINT32_MAX) next->nights_not_done++;
        return;
    }
    next->nights_not_done = 0;
    if (result->verdict != FRESHRULE_SAME) return;
    next->trusted = trusted > night->oldest_answer ? trusted : night->oldest_answer;
    next->engine = night->stored.engine;
    next->image = night->stored.image;
}

void freshrule_judge(const freshrule_past *past, const freshrule_night *night, freshrule_result *result) {
    const freshrule_past before = *past;
    memset(result, 0, sizeof *result);
    result->next = before;
    if (can_be_compared(night)) {
        freshrule_compare(night, result);
        freshrule_mark(night, result);
    }
    result->verdict = verdict_of(night, result);
    move_on(night, result);
    result->loud = result->verdict == FRESHRULE_NOT_DONE && result->next.nights_not_done >= FRESHRULE_LOUD_NIGHTS;
    if (result->verdict != FRESHRULE_DIFFERS) return;
    result->doubt.from = first_in_doubt(trusted_of(&before, &night->stored), night->oldest_answer);
    result->doubt.engine = night->stored.engine;
    result->doubt.image = night->stored.image;
}

static bool in_doubt(const freshrule_doubt *doubt, const freshrule_proof *proof) {
    if (doubt->from == 0 || proof->answer < doubt->from) return false;
    return same(&proof->engine, &doubt->engine) && same(&proof->image, &doubt->image);
}

freshrule_row freshrule_concerned(const freshrule_doubt *doubt, const freshrule_proof *proofs, uint32_t count) {
    freshrule_row row = {0, 0, 0};
    for (uint32_t index = 0; index < count; index++) {
        uint64_t answer = proofs[index].answer;
        if (!in_doubt(doubt, &proofs[index])) continue;
        if (row.count == 0 || answer < row.first) row.first = answer;
        if (answer > row.last) row.last = answer;
        row.count++;
    }
    return row;
}
