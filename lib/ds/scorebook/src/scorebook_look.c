#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/ds/scorebook/scorebook.h"
#include "lib/ds/scorebook/src/scorebook_internal.h"

typedef struct scorebook_tally {
    uint32_t pieces;
    uint32_t hits;
    uint32_t of;
} scorebook_tally;

bool scorebook_has(const scorebook_piece *piece, uint32_t marks) {
    return (piece->marks & marks) != 0;
}

static uint64_t passed(int64_t from_us, int64_t until_us) {
    return until_us > from_us ? (uint64_t)until_us - (uint64_t)from_us : 0;
}

static bool trial_over(const scorebook_piece *piece, int64_t now_us) {
    return passed(piece->ended_us, now_us) > SCOREBOOK_TRIAL_US;
}

static bool taken_back_in_time(const scorebook_piece *piece) {
    return scorebook_has(piece, SCOREBOOK_MARK_TAKEN_BACK) && passed(piece->ended_us, piece->taken_back_us) <= SCOREBOOK_TRIAL_US;
}

scorebook_end scorebook_end_of(const scorebook_piece *piece, int64_t now_us) {
    if (scorebook_has(piece, SCOREBOOK_MARK_GIVEN_UP)) return SCOREBOOK_IS_NOT_ACCEPTED;
    if (!scorebook_has(piece, SCOREBOOK_MARK_LANDED)) return SCOREBOOK_IS_OPEN;
    if (taken_back_in_time(piece)) return SCOREBOOK_IS_NOT_ACCEPTED;
    return trial_over(piece, now_us) ? SCOREBOOK_IS_ACCEPTED : SCOREBOOK_IS_OPEN;
}

static scorebook_tally yes_or_no(bool counts, bool hit) {
    if (!counts) return (scorebook_tally){0};
    return (scorebook_tally){.pieces = 1, .hits = hit ? 1 : 0, .of = 1};
}

static scorebook_tally right_of(const scorebook_piece *piece, uint32_t of) {
    if (!scorebook_has(piece, SCOREBOOK_MARK_READ)) return (scorebook_tally){0};
    return (scorebook_tally){.pieces = 1, .hits = piece->right, .of = of};
}

static scorebook_tally accepted_of(const scorebook_piece *piece, int64_t now_us) {
    scorebook_end end = scorebook_end_of(piece, now_us);
    return yes_or_no(end != SCOREBOOK_IS_OPEN && trial_over(piece, now_us), end == SCOREBOOK_IS_ACCEPTED);
}

static scorebook_tally tally_of(const scorebook_piece *piece, scorebook_measure measure, int64_t now_us) {
    bool sent_back = scorebook_has(piece, SCOREBOOK_MARK_SENT_BACK);
    switch (measure) {
        case SCOREBOOK_GREEN_AT_ONCE:
            return yes_or_no(scorebook_has(piece, SCOREBOOK_MARK_CHECKED), scorebook_has(piece, SCOREBOOK_MARK_GREEN));
        case SCOREBOOK_NEVER_SENT_BACK: return yes_or_no(sent_back || scorebook_has(piece, SCOREBOOK_MARK_LANDED), !sent_back);
        case SCOREBOOK_ACCEPTED: return accepted_of(piece, now_us);
        case SCOREBOOK_RIGHT_FINDINGS: return right_of(piece, piece->findings);
        case SCOREBOOK_FAULTS_NAMED: return right_of(piece, piece->right + piece->missed);
    }
    return (scorebook_tally){0};
}

scorebook_share scorebook_look(const scorebook_cell *cell, scorebook_measure measure, int64_t now_us) {
    scorebook_share share = {0};
    uint32_t count = cell == NULL ? 0 : cell->count;
    for (uint32_t slot = 0; slot < count; slot++) {
        scorebook_tally tally = tally_of(&cell->pieces[slot], measure, now_us);
        share.pieces += tally.pieces;
        share.hits += tally.hits;
        share.of += tally.of;
    }
    share.enough = share.pieces >= SCOREBOOK_ENOUGH && share.of >= SCOREBOOK_ENOUGH;
    if (!share.enough) return share;
    uint64_t ppm = (uint64_t)share.hits * SCOREBOOK_WHOLE_PPM / share.of;
    share.share_ppm = ppm <= SCOREBOOK_WHOLE_PPM ? ppm & UINT32_MAX : SCOREBOOK_WHOLE_PPM;
    share.range = scorebook_range_of(share.hits, share.of);
    return share;
}

scorebook_sums scorebook_sum(const scorebook_cell *cell, int64_t now_us) {
    scorebook_sums sums = {0};
    sums.pieces = cell == NULL ? 0 : cell->count;
    for (uint32_t slot = 0; slot < sums.pieces; slot++) {
        const scorebook_piece *piece = &cell->pieces[slot];
        scorebook_end end = scorebook_end_of(piece, now_us);
        sums.price = scorebook_plus(sums.price, piece->price);
        sums.share_ppm += piece->share_ppm;
        sums.tries += piece->tries;
        sums.open += end == SCOREBOOK_IS_OPEN ? 1u : 0u;
        sums.accepted += end == SCOREBOOK_IS_ACCEPTED ? 1u : 0u;
    }
    return sums;
}

scorebook_difference scorebook_compare(const scorebook_cell *left, const scorebook_cell *right, scorebook_measure measure, int64_t now_us) {
    scorebook_share mine = scorebook_look(left, measure, now_us);
    scorebook_share other = scorebook_look(right, measure, now_us);
    if (!mine.enough || !other.enough) return SCOREBOOK_TOO_FEW;
    if (mine.range.low_ppm > other.range.high_ppm) return SCOREBOOK_BETTER;
    return mine.range.high_ppm < other.range.low_ppm ? SCOREBOOK_WORSE : SCOREBOOK_NO_DIFFERENCE_SEEN;
}
