#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/buildwork/catalog/buildwork_read.h"
#include "lib/mod/buildwork/catalog/src/buildwork_rules.h"

typedef struct outcome_rule {
    buildwork_must answer;
    buildwork_must before;
    buildwork_must test;
} outcome_rule;

typedef struct night_rule {
    buildwork_must answer;
    buildwork_must compared;
    buildwork_must differs;
    buildwork_must repeats;
    buildwork_must missed;
} night_rule;

static const outcome_rule outcomes[BUILDWORK_PROOF_NO_TEST + 1] = {
    [BUILDWORK_PROOF] = {BUILDWORK_ALWAYS, BUILDWORK_ALWAYS, BUILDWORK_ALWAYS},
    [BUILDWORK_PROOF_ALL_GREEN] = {BUILDWORK_ALWAYS, BUILDWORK_ALWAYS, BUILDWORK_NEVER},
    [BUILDWORK_PROOF_NOT_BUILT] = {BUILDWORK_ALWAYS, BUILDWORK_ALWAYS, BUILDWORK_NEVER},
    [BUILDWORK_PROOF_DOES_NOT_FIT] = {BUILDWORK_NEVER, BUILDWORK_NEVER, BUILDWORK_NEVER},
    [BUILDWORK_PROOF_OTHER_TESTS] = {BUILDWORK_ALWAYS, BUILDWORK_ALWAYS, BUILDWORK_ALWAYS},
    [BUILDWORK_PROOF_TOO_MANY_REDS] = {BUILDWORK_ALWAYS, BUILDWORK_ALWAYS, BUILDWORK_NEVER},
    [BUILDWORK_PROOF_CANNOT_SAY] = {BUILDWORK_EITHER, BUILDWORK_EITHER, BUILDWORK_NEVER},
    [BUILDWORK_PROOF_OVERTAKEN] = {BUILDWORK_NEVER, BUILDWORK_NEVER, BUILDWORK_NEVER},
    [BUILDWORK_PROOF_RED_BEFORE] = {BUILDWORK_EITHER, BUILDWORK_ALWAYS, BUILDWORK_ALWAYS},
    [BUILDWORK_PROOF_BEFORE_NOT_KNOWN] = {BUILDWORK_ALWAYS, BUILDWORK_ALWAYS, BUILDWORK_ALWAYS},
    [BUILDWORK_PROOF_NO_TEST] = {BUILDWORK_NEVER, BUILDWORK_NEVER, BUILDWORK_NEVER},
};

static const night_rule nights[BUILDWORK_NIGHT_NOTHING + 1] = {
    [BUILDWORK_NIGHT_SAME] = {BUILDWORK_ALWAYS, BUILDWORK_ALWAYS, BUILDWORK_NEVER, BUILDWORK_NEVER, BUILDWORK_NEVER},
    [BUILDWORK_NIGHT_DIFFERS] = {BUILDWORK_ALWAYS, BUILDWORK_ALWAYS, BUILDWORK_ALWAYS, BUILDWORK_EITHER, BUILDWORK_NEVER},
    [BUILDWORK_NIGHT_UNSTEADY] = {BUILDWORK_ALWAYS, BUILDWORK_ALWAYS, BUILDWORK_ALWAYS, BUILDWORK_ALWAYS, BUILDWORK_NEVER},
    [BUILDWORK_NIGHT_NOT_DONE] = {BUILDWORK_EITHER, BUILDWORK_NEVER, BUILDWORK_NEVER, BUILDWORK_NEVER, BUILDWORK_ALWAYS},
    [BUILDWORK_NIGHT_NOTHING] = {BUILDWORK_ALWAYS, BUILDWORK_NEVER, BUILDWORK_NEVER, BUILDWORK_NEVER, BUILDWORK_NEVER},
};

bool buildwork_joined_sound(const buildwork_joined *joined) {
    return joined->with < joined->asked;
}

bool buildwork_cancelled_sound(const buildwork_cancelled *cancelled) {
    return (cancelled->edit != 0) == (cancelled->why == BUILDWORK_ENDS_NEWER_EDIT);
}

static bool said_of_answer(uint8_t said) {
    return said != 0 && said <= BUILDWORK_SAID_MACHINE_FAULT && said != BUILDWORK_SAID_BOTH_CHANGED;
}

bool buildwork_told_sound(const buildwork_told *told) {
    if (told->what == BUILDWORK_TELLS_ANSWERED) return said_of_answer(told->said);
    if (told->what == BUILDWORK_TELLS_FITTED) return told->said == BUILDWORK_SAID_BOTH_CHANGED || told->said == BUILDWORK_SAID_NOT_PROVEN;
    if (told->what == BUILDWORK_TELLS_WITHDRAWN) return told->said == BUILDWORK_SAID_NO_LONGER_COUNTS;
    return told->what == BUILDWORK_TELLS_PROOF && told->said == BUILDWORK_SAID_PROOF;
}

bool buildwork_withdrawn_sound(const buildwork_withdrawn *withdrawn, uint64_t number) {
    bool at_night = withdrawn->why == BUILDWORK_DOUBT_FRESH;
    if (withdrawn->first > withdrawn->last || withdrawn->last >= number) return false;
    if (!buildwork_digest_set(withdrawn->engine) || !buildwork_digest_set(withdrawn->image)) return false;
    return (withdrawn->witness != 0) == at_night && (withdrawn->night != 0) == at_night && (withdrawn->person != 0) != at_night;
}

static bool row_sound(ev_bytes rows, uint32_t place) {
    buildwork_proof_row row;
    memcpy(&row, rows.bytes + (size_t)place * sizeof row, sizeof row);
    return row.test != 0 && buildwork_digest_set(row.tree) == (row.fits == BUILDWORK_FITS);
}

bool buildwork_proof_asked_sound(const buildwork_proof_asked *proof, ev_bytes rows) {
    if (!buildwork_digest_set(proof->list) || !buildwork_digest_set(proof->tree)) return false;
    if (proof->rows == 0 || rows.len != proof->rows * sizeof(buildwork_proof_row)) return false;
    for (uint32_t place = 0; place < proof->rows; place++) {
        if (!row_sound(rows, place)) return false;
    }
    return true;
}

bool buildwork_proof_answered_sound(const buildwork_proof_answered *answered) {
    if (answered->outcome == 0 || answered->outcome > BUILDWORK_PROOF_NO_TEST) return false;
    const outcome_rule *rule = &outcomes[answered->outcome];
    return buildwork_must_holds(rule->answer, answered->answer) && buildwork_must_holds(rule->before, answered->before)
        && buildwork_must_holds(rule->test, answered->test);
}

static bool night_named(const buildwork_night_judged *night) {
    if (night->asked == 0 && night->answer != 0) return false;
    if (night->asked != 0 && night->version == 0) return false;
    return night->repeats != 0 || !buildwork_digest_set(night->details);
}

bool buildwork_night_judged_sound(const buildwork_night_judged *night) {
    if (night->result == 0 || night->result > BUILDWORK_NIGHT_NOTHING || !night_named(night)) return false;
    const night_rule *rule = &nights[night->result];
    if (!buildwork_must_holds(rule->answer, night->answer) || !buildwork_must_holds(rule->compared, night->compared)) return false;
    if (!buildwork_must_holds(rule->differs, night->differs) || !buildwork_must_holds(rule->repeats, night->repeats)) return false;
    return buildwork_must_holds(rule->missed, night->missed);
}

bool buildwork_returned_sound(const buildwork_returned *returned) {
    return buildwork_digest_set(returned->answer) && returned->own >= returned->asked;
}

bool buildwork_list_taken_sound(const buildwork_list_taken *taken) {
    return buildwork_digest_set(taken->list) && (taken->round != 0) == (taken->what == BUILDWORK_TAKEN_TO_REPEAT);
}
