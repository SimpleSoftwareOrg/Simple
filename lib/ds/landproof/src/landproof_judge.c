#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/ds/landproof/landproof.h"
#include "lib/ds/landproof/src/landproof_internal.h"

static buildask_judged judge_counts(const landproof_ask *ask, const buildask_answer *answer) {
    uint64_t targets = ask->question->target_count;
    buildask_list list = {.digest = ask->order->question.required, .pairs = targets * LANDPROOF_MODE_COUNT};
    if (targets > UINT64_MAX / LANDPROOF_MODE_COUNT) list.pairs = 0;
    return buildask_judge_by_digest(answer, &ask->order->question, ask->rules, &list);
}

static bool is_for_this(const landproof_ask *ask) {
    return landproof_digest_same(ask->answer->asker.bytes, ask->question->digest.bytes)
        && landproof_digest_same(ask->answer->key.bytes, ask->order->question.key.bytes);
}

static bool level_reached(const landproof_ask *ask) {
    uint32_t made = ask->answer->level;
    uint32_t asked = ask->level;
    return asked >= BUILDASK_REHEARSAL && made >= asked && made <= BUILDASK_CLEAN_MACHINE;
}

static landproof_result enter_green(landproof *proof, const landproof_ask *ask, landproof_view *view) {
    const landproof_row *row = landproof_row_of(proof, &ask->question->digest);
    (void)landproof_lines_clear(ask, view);
    if (row != NULL && row->word == LANDPROOF_STANDS_RED) {
        view->differs = true;
        return LANDPROOF_RED;
    }
    if (!level_reached(ask)) return LANDPROOF_LOWER_LEVEL;
    if (row != NULL) return row->word == LANDPROOF_STANDS_GREEN ? LANDPROOF_GREEN : LANDPROOF_RED_ALL_CLEARED;
    landproof_remember(proof, ask, LANDPROOF_STANDS_GREEN, view);
    return LANDPROOF_GREEN;
}

static landproof_result enter_red(landproof *proof, const landproof_ask *ask, buildask_answer *room, landproof_view *view) {
    const landproof_row *row = landproof_row_of(proof, &ask->question->digest);
    buildask_judged rest;
    view->differs = row != NULL && row->word == LANDPROOF_STANDS_GREEN;
    if (row != NULL && row->word == LANDPROOF_STANDS_RED && row->number != ask->number) return LANDPROOF_RED;
    landproof_remember(proof, ask, LANDPROOF_STANDS_RED, view);
    if (!landproof_lines_clear(ask, view)) return LANDPROOF_RED;
    landproof_remember(proof, ask, LANDPROOF_STANDS_CLEARED, view);
    landproof_strike_reds(ask->answer, room);
    rest = judge_counts(ask, room);
    view->reason = rest.reason;
    if (rest.verdict != BUILDASK_GREEN) return LANDPROOF_NOT_PROVEN;
    return level_reached(ask) ? LANDPROOF_RED_ALL_CLEARED : LANDPROOF_LOWER_LEVEL;
}

static landproof_result judge(landproof *proof, const landproof_ask *ask, buildask_answer *room, landproof_view *view) {
    buildask_judged judged;
    if (!landproof_same(ask->order, ask->question)) return LANDPROOF_OTHER_QUESTION;
    if (ask->answer == NULL || ask->number == 0) return LANDPROOF_MISSING;
    if (!is_for_this(ask)) return LANDPROOF_OTHER_QUESTION;
    judged = judge_counts(ask, ask->answer);
    view->reason = judged.reason;
    if (judged.verdict == BUILDASK_GREEN) return enter_green(proof, ask, view);
    if (judged.verdict == BUILDASK_RED) return enter_red(proof, ask, room, view);
    return judged.verdict == BUILDASK_MACHINE_FAULT ? LANDPROOF_MACHINE_FAULT : LANDPROOF_NOT_PROVEN;
}

void landproof_judge(landproof *proof, const landproof_ask *ask, buildask_answer *room, landproof_view *view) {
    const landproof_row *row;
    *view = (landproof_view){.result = LANDPROOF_MISSING};
    view->result = judge(proof, ask, room, view);
    row = landproof_row_of(proof, &ask->question->digest);
    view->stands = row == NULL ? 0 : row->number;
}

bool landproof_may_land(const landquestion *question, const landproof_view *view) {
    bool moves = question->use == LANDQUESTION_LATEST || question->use == LANDQUESTION_GOOD;
    bool proven = view->result == LANDPROOF_GREEN || view->result == LANDPROOF_RED_ALL_CLEARED;
    return moves && proven && view->refusal == LANDPROOF_LINES_FINE;
}

bool landproof_build_it(landproof_result result) {
    return result == LANDPROOF_MISSING || result == LANDPROOF_NOT_PROVEN || result == LANDPROOF_MACHINE_FAULT;
}
