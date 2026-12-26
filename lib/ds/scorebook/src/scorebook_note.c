#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/ds/scorebook/scorebook.h"
#include "lib/ds/scorebook/src/scorebook_internal.h"

static const scorebook_key nobody;

static bool fact_ok(const scorebook_fact *fact) {
    if (fact->key.job == 0 || fact->item == 0 || fact->at_us < 0) return false;
    if (fact->what < SCOREBOOK_TRIED || fact->what > SCOREBOOK_READ) return false;
    if (fact->findings > SCOREBOOK_FINDINGS_MOST || fact->missed > SCOREBOOK_FINDINGS_MOST) return false;
    return fact->right <= fact->findings;
}

static bool same_key(const scorebook_key *left, const scorebook_key *right) {
    return left->job == right->job && left->work_class == right->work_class && left->model == right->model;
}

static uint32_t place_of(const scorebook_cell *cells, uint32_t capacity, const scorebook_key *key) {
    uint32_t place = 0;
    while (place < capacity && !same_key(&cells[place].key, key)) place++;
    return place;
}

const scorebook_cell *scorebook_find(const scorebook_cell *cells, uint32_t capacity, const scorebook_key *key) {
    uint32_t place = place_of(cells, capacity, key);
    return key->job == 0 || place == capacity ? NULL : &cells[place];
}

uint64_t scorebook_plus(uint64_t left, uint64_t right) {
    return left > UINT64_MAX - right ? UINT64_MAX : left + right;
}

static uint32_t plus(uint32_t left, uint32_t right) {
    return left > UINT32_MAX - right ? UINT32_MAX : left + right;
}

static scorebook_rc tried(scorebook_piece *piece, const scorebook_fact *fact) {
    piece->tries = plus(piece->tries, 1);
    piece->price = scorebook_plus(piece->price, fact->price);
    piece->share_ppm = plus(piece->share_ppm, fact->share_ppm);
    return SCOREBOOK_NOTED;
}

static scorebook_rc first(scorebook_piece *piece, uint32_t seen, uint32_t marks) {
    if (scorebook_has(piece, seen)) return SCOREBOOK_NOTHING_NEW;
    piece->marks |= marks;
    return SCOREBOOK_NOTED;
}

static scorebook_rc ended(scorebook_piece *piece, uint32_t mark, int64_t at_us) {
    scorebook_rc rc = first(piece, SCOREBOOK_MARK_LANDED | SCOREBOOK_MARK_GIVEN_UP, mark);
    if (rc == SCOREBOOK_NOTED) piece->ended_us = at_us;
    return rc;
}

static scorebook_rc taken_back(scorebook_piece *piece, int64_t at_us) {
    scorebook_rc rc = SCOREBOOK_NOT_LANDED;
    if (scorebook_has(piece, SCOREBOOK_MARK_LANDED)) rc = first(piece, SCOREBOOK_MARK_TAKEN_BACK, SCOREBOOK_MARK_TAKEN_BACK);
    if (rc == SCOREBOOK_NOTED) piece->taken_back_us = at_us;
    return rc;
}

static scorebook_rc was_read(scorebook_piece *piece, const scorebook_fact *fact) {
    piece->marks |= SCOREBOOK_MARK_READ;
    piece->findings = fact->findings;
    piece->right = fact->right;
    piece->missed = fact->missed;
    return SCOREBOOK_NOTED;
}

static scorebook_rc apply(scorebook_piece *piece, const scorebook_fact *fact) {
    switch (fact->what) {
        case SCOREBOOK_TRIED: return tried(piece, fact);
        case SCOREBOOK_CHECK_GREEN: return first(piece, SCOREBOOK_MARK_CHECKED, SCOREBOOK_MARK_CHECKED | SCOREBOOK_MARK_GREEN);
        case SCOREBOOK_CHECK_RED: return first(piece, SCOREBOOK_MARK_CHECKED, SCOREBOOK_MARK_CHECKED);
        case SCOREBOOK_SENT_BACK: return first(piece, SCOREBOOK_MARK_SENT_BACK, SCOREBOOK_MARK_SENT_BACK);
        case SCOREBOOK_LANDED: return ended(piece, SCOREBOOK_MARK_LANDED, fact->at_us);
        case SCOREBOOK_TAKEN_BACK: return taken_back(piece, fact->at_us);
        case SCOREBOOK_GIVEN_UP: return ended(piece, SCOREBOOK_MARK_GIVEN_UP, fact->at_us);
        case SCOREBOOK_READ: return was_read(piece, fact);
    }
    return SCOREBOOK_BAD_FACT;
}

static scorebook_piece *open_piece(scorebook_cell *cell, const scorebook_fact *fact) {
    scorebook_piece *piece = &cell->pieces[cell->next];
    cell->key = fact->key;
    *piece = (scorebook_piece){.item = fact->item};
    cell->next = (cell->next + 1u) % SCOREBOOK_PIECES;
    if (cell->count < SCOREBOOK_PIECES) cell->count++;
    return piece;
}

static scorebook_rc note_in(scorebook_cell *cell, const scorebook_fact *fact) {
    uint32_t slot = 0;
    while (slot < cell->count && cell->pieces[slot].item != fact->item) slot++;
    if (slot < cell->count) return apply(&cell->pieces[slot], fact);
    return fact->what == SCOREBOOK_TRIED ? apply(open_piece(cell, fact), fact) : SCOREBOOK_NO_SUCH_PIECE;
}

scorebook_rc scorebook_note(scorebook_cell *cells, uint32_t capacity, const scorebook_fact *fact) {
    uint32_t place;
    if (!fact_ok(fact)) return SCOREBOOK_BAD_FACT;
    place = place_of(cells, capacity, &fact->key);
    if (place == capacity && fact->what != SCOREBOOK_TRIED) return SCOREBOOK_NO_SUCH_PIECE;
    if (place == capacity) place = place_of(cells, capacity, &nobody);
    return place == capacity ? SCOREBOOK_NO_ROOM : note_in(&cells[place], fact);
}
