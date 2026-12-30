#include <string.h>

#include "lib/mod/explore/exploreplan/src/exploreplan_part.h"

uint32_t exploreplan_target_index_by_id(const exploreplan_book *book, uint32_t target) {
    if (target == 0) return EXPLOREPLAN_NO_INDEX;
    for (uint32_t idx = 0; idx < EXPLOREPLAN_MAX_TARGETS; idx++) {
        if (book->targets[idx].used != 0 && book->targets[idx].target == target) return idx;
    }
    return EXPLOREPLAN_NO_INDEX;
}

static bool target_matches_ref(const exploreplan_target *tgt, const exploreplan_target_ref *ref, uint64_t name_no) {
    if (tgt->used == 0 || tgt->name_no != name_no) return false;
    if (tgt->project != ref->project || tgt->kind != ref->kind) return false;
    if (tgt->name_bytes != ref->name_bytes) return false;
    return memcmp(tgt->name, ref->name, ref->name_bytes) == 0;
}

uint32_t exploreplan_target_index_by_ref(const exploreplan_book *book, const exploreplan_target_ref *ref,
                                         uint64_t name_no) {
    for (uint32_t idx = 0; idx < EXPLOREPLAN_MAX_TARGETS; idx++) {
        if (target_matches_ref(&book->targets[idx], ref, name_no)) return idx;
    }
    return EXPLOREPLAN_NO_INDEX;
}

uint32_t exploreplan_row_index_by_version(const exploreplan_book *book, uint64_t version) {
    if (version == 0) return EXPLOREPLAN_NO_INDEX;
    for (uint32_t idx = 0; idx < EXPLOREPLAN_MAX_ROWS; idx++) {
        if (book->rows[idx].used != 0 && book->rows[idx].pick.version == version) return idx;
    }
    return EXPLOREPLAN_NO_INDEX;
}

uint32_t exploreplan_row_index_by_target_version(const exploreplan_book *book, uint32_t target, uint64_t version) {
    uint32_t idx = exploreplan_row_index_by_version(book, version);
    return idx != EXPLOREPLAN_NO_INDEX && book->rows[idx].target == target ? idx : EXPLOREPLAN_NO_INDEX;
}

uint32_t exploreplan_row_index_by_app(const exploreplan_book *book, uint32_t target_idx,
                                      const uint8_t app_digest[EXPLORE_DIGEST_BYTES]) {
    for (uint32_t idx = 0; idx < EXPLOREPLAN_MAX_ROWS; idx++) {
        const exploreplan_row *row = &book->rows[idx];
        if (row->used == 0 || row->target_idx != target_idx) continue;
        if (memcmp(row->app_digest, app_digest, EXPLORE_DIGEST_BYTES) == 0) return idx;
    }
    return EXPLOREPLAN_NO_INDEX;
}

uint32_t exploreplan_find_free_row(const exploreplan_book *book) {
    for (uint32_t idx = 0; idx < EXPLOREPLAN_MAX_ROWS; idx++) {
        if (book->rows[idx].used == 0) return idx;
    }
    return EXPLOREPLAN_NO_INDEX;
}

static bool row_is_duller(const exploreplan_row *cand, const exploreplan_row *best) {
    if (cand->pick.dull_pieces > best->pick.dull_pieces) return true;
    if (cand->pick.dull_pieces < best->pick.dull_pieces) return false;
    return cand->pick.version < best->pick.version;
}

uint32_t exploreplan_find_evict_row(const exploreplan_book *book) {
    uint32_t best = EXPLOREPLAN_NO_INDEX;
    for (uint32_t idx = 0; idx < EXPLOREPLAN_MAX_ROWS; idx++) {
        const exploreplan_row *row = &book->rows[idx];
        if (row->used == 0 || exploreplan_row_rank(row) != EXPLORE_RANK_REST) continue;
        if (best == EXPLOREPLAN_NO_INDEX || row_is_duller(row, &book->rows[best])) best = idx;
    }
    return best;
}

static bool target_is_pinned(const exploreplan_target *tgt, uint32_t left) {
    return left != 0 || tgt->person_held != 0 || tgt->open_cases != 0;
}

uint32_t exploreplan_find_free_target(const exploreplan_book *book, uint32_t releasing_tgt) {
    uint32_t evict = EXPLOREPLAN_NO_INDEX;
    for (uint32_t idx = 0; idx < EXPLOREPLAN_MAX_TARGETS; idx++) {
        const exploreplan_target *tgt = &book->targets[idx];
        if (tgt->used == 0) return idx;
        uint32_t left = tgt->row_count;
        if (idx == releasing_tgt && left > 0) left--;
        if (target_is_pinned(tgt, left)) continue;
        if (evict == EXPLOREPLAN_NO_INDEX || tgt->target < book->targets[evict].target) evict = idx;
    }
    return evict;
}

static uint32_t find_free_stop(const exploreplan_book *book) {
    for (uint32_t idx = 0; idx < EXPLOREPLAN_MAX_STOPS; idx++) {
        if (book->stops[idx].used == 0) return idx;
    }
    return EXPLOREPLAN_NO_INDEX;
}

bool exploreplan_can_leave(const exploreplan_book *book, const exploreplan_row *row) {
    return row->announced == 0 || find_free_stop(book) != EXPLOREPLAN_NO_INDEX;
}

void exploreplan_record_of(const exploreplan_book *book, const exploreplan_row *row, explore_target *record) {
    const exploreplan_target *target = &book->targets[row->target_idx];
    memset(record, 0, sizeof *record);
    record->version = row->pick.version;
    record->good_version = row->good_version;
    record->told = row->told;
    record->app_first = row->app_first;
    record->screens_first = row->screens_first;
    memcpy(record->app_digest, row->app_digest, EXPLORE_DIGEST_BYTES);
    memcpy(record->screens_digest, row->screens_digest, EXPLORE_DIGEST_BYTES);
    record->target = target->target;
    record->project = target->project;
    record->weight = EXPLOREPLAN_DEFAULT_WEIGHT;
    record->name_bytes = target->name_bytes;
    record->rank = exploreplan_row_rank(row);
    record->kind = target->kind;
    record->is_on = 1;
    record->live = row->live;
    record->why = row->why;
}

void exploreplan_add_stop(exploreplan_book *book, const exploreplan_row *row, const exploreplan_off *off) {
    const exploreplan_target *target = &book->targets[row->target_idx];
    uint32_t idx = find_free_stop(book);
    if (idx == EXPLOREPLAN_NO_INDEX) return;
    exploreplan_pending_stop *stop = &book->stops[idx];
    exploreplan_record_of(book, row, &stop->record);
    stop->record.told = off->told;
    stop->record.why = off->why;
    stop->record.rank = EXPLORE_RANK_REST;
    stop->record.is_on = 0;
    stop->record.live = 0;
    stop->last_emit_us = target->last_emit_us;
    stop->has_emitted = target->has_emitted;
    stop->used = 1;
    memcpy(stop->name, target->name, target->name_bytes);
}

static uint32_t place_of_stop(const exploreplan_book *book, uint32_t target, uint64_t version) {
    for (uint32_t idx = 0; idx < EXPLOREPLAN_MAX_STOPS; idx++) {
        const exploreplan_pending_stop *stop = &book->stops[idx];
        if (stop->used != 0 && stop->record.target == target && stop->record.version == version) return idx;
    }
    return EXPLOREPLAN_NO_INDEX;
}

bool exploreplan_has_stop(const exploreplan_book *book, uint32_t target, uint64_t version) {
    return place_of_stop(book, target, version) != EXPLOREPLAN_NO_INDEX;
}

void exploreplan_remove_stop(exploreplan_book *book, uint32_t target, uint64_t version) {
    uint32_t idx = place_of_stop(book, target, version);
    if (idx != EXPLOREPLAN_NO_INDEX) memset(&book->stops[idx], 0, sizeof book->stops[idx]);
}

void exploreplan_drop_row(exploreplan_book *book, uint32_t row_idx, const exploreplan_off *off) {
    exploreplan_row *row = &book->rows[row_idx];
    exploreplan_target *target = &book->targets[row->target_idx];
    if (row->announced != 0) exploreplan_add_stop(book, row, off);
    exploreplan_hist_put(target, row);
    if (target->row_count > 0) target->row_count--;
    memset(row, 0, sizeof *row);
}

uint32_t exploreplan_hist_find(const exploreplan_target *target, const uint8_t app_digest[EXPLORE_DIGEST_BYTES]) {
    for (uint32_t place = 0; place < target->hist_count; place++) {
        if (memcmp(target->hist[place].app_digest, app_digest, EXPLORE_DIGEST_BYTES) == 0) return place;
    }
    return EXPLOREPLAN_NO_INDEX;
}

void exploreplan_hist_drop(exploreplan_target *target, uint32_t place) {
    if (place >= target->hist_count) return;
    target->hist_count--;
    uint32_t behind = target->hist_count - place;
    memmove(&target->hist[place], &target->hist[place + 1], behind * sizeof target->hist[0]);
    memset(&target->hist[target->hist_count], 0, sizeof target->hist[0]);
}

void exploreplan_hist_put(exploreplan_target *target, const exploreplan_row *row) {
    if (target->hist_count == EXPLOREPLAN_HISTORY) {
        exploreplan_hist_drop(target, 0);
        target->hist_lost = 1;
    }
    exploreplan_hist_entry *entry = &target->hist[target->hist_count];
    memcpy(entry->app_digest, row->app_digest, EXPLORE_DIGEST_BYTES);
    entry->app_first = row->app_first;
    entry->last_version = row->pick.version;
    entry->last_screens_first = row->screens_first;
    target->hist_count++;
}
