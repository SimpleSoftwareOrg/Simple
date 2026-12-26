#include <string.h>

#include "lib/mod/worktree/catalog/src/worktree_rules.h"

enum { HAS_KEY = 1, HAS_OLD = 2, HAS_NEW = 4 };

static bool gone_twice_holds(const worktree_edited *edited) {
    if (edited->mode != WORKTREE_MODE_GONE || edited->mode_before != WORKTREE_MODE_GONE) return true;
    if (edited->made_by == WORKTREE_MADE_BY_MOVE) return edited->as_version == 1;
    return edited->made_by == WORKTREE_MADE_BY_TAKE_OVER && edited->as_version == 0;
}

static bool content_stays(const worktree_edited *edited) {
    return edited->taken_out == 0 && memcmp(edited->before, edited->after, sizeof edited->after) == 0;
}

static bool same_content_holds(const worktree_edited *edited) {
    if (!content_stays(edited)) return true;
    if (edited->removed != 0 || edited->added != 0) return false;
    return edited->made_by != WORKTREE_MADE_BY_MOVE || edited->place == 0;
}

static bool may_close(const worktree_edited *edited) {
    if (edited->last == 0) return true;
    if (edited->made_by == WORKTREE_MADE_BY_MOVE) return false;
    if (edited->made_by != WORKTREE_MADE_BY_TAKE_OVER) return true;
    return edited->mode != edited->mode_before || !content_stays(edited);
}

static bool mode_has_bytes(uint8_t mode) {
    return mode != WORKTREE_MODE_GONE && mode != WORKTREE_MODE_REPOSITORY;
}

static bool size_holds(const worktree_edited *edited) {
    if (!mode_has_bytes(edited->mode) && edited->size != 0) return false;
    if (!mode_has_bytes(edited->mode_before) && (edited->place != 0 || edited->removed != 0)) return false;
    return (uint64_t)edited->place + edited->added <= edited->size;
}

static bool added_holds(const worktree_edited *edited) {
    bool in_blob = worktree_is_there(edited->blob);
    if (edited->taken_out != 0) return mode_has_bytes(edited->mode) && !in_blob && edited->text_bytes == 0;
    if (edited->added > WORKTREE_TEXT_MOST) return in_blob && edited->text_bytes == 0;
    return !in_blob && edited->text_bytes == edited->added;
}

static bool digests_hold(const worktree_edited *edited) {
    bool was_there = edited->mode_before != WORKTREE_MODE_GONE;
    bool is_told = edited->mode != WORKTREE_MODE_GONE && edited->taken_out == 0;
    return worktree_is_there(edited->before) == was_there && worktree_is_there(edited->after) == is_told &&
           worktree_is_there(edited->digest) == (edited->last != 0);
}

bool worktree_edited_holds(const unsigned char *payload, const worktree_texts *texts) {
    worktree_edited edited;
    memcpy(&edited, payload, sizeof edited);
    if (edited.made_by == WORKTREE_MADE_BY_TAKE_OVER && edited.edit != 1) return false;
    return worktree_path_holds(texts->parts[WORKTREE_EDITED_PATH]) && digests_hold(&edited) && gone_twice_holds(&edited) &&
           may_close(&edited) && same_content_holds(&edited) && size_holds(&edited) && added_holds(&edited);
}

static bool row_shape_holds(const worktree_row_said *row) {
    uint32_t given = (row->key_bytes != 0 ? HAS_KEY : 0u) | (row->old_bytes != 0 ? HAS_OLD : 0u) | (row->new_bytes != 0 ? HAS_NEW : 0u);
    switch (row->kind) {
    case WORKTREE_ROW_END: return given == HAS_NEW;
    case WORKTREE_ROW_LIST: return given == (HAS_KEY | HAS_NEW);
    case WORKTREE_ROW_SWAP: return given == (HAS_OLD | HAS_NEW);
    default: return given == HAS_OLD || given == (HAS_KEY | HAS_OLD);
    }
}

static bool row_is_empty(const worktree_row_said *row) {
    return row->key_bytes == 0 && row->old_bytes == 0 && row->new_bytes == 0;
}

static bool row_may_close(const worktree_row_said *row) {
    if (row->last == 0) return true;
    if (row->state == WORKTREE_ROW_LOST) return false;
    return row->state != WORKTREE_ROW_IS_THERE || row->taken_out != 0 || !row_is_empty(row);
}

static bool row_texts_hold(const worktree_row_said *row) {
    bool is_empty = row_is_empty(row);
    if (row->taken_out != 0) return is_empty;
    if (row->state == WORKTREE_ROW_TAKEN_BACK || row->state == WORKTREE_ROW_LOST) return is_empty;
    if (row->state == WORKTREE_ROW_IS_THERE && is_empty) return true;
    return row_shape_holds(row);
}

static bool row_code_holds(const worktree_row_said *row) {
    switch (row->state) {
    case WORKTREE_ROW_SAID: return row->code <= WORKTREE_ROW_CHANGED;
    case WORKTREE_ROW_LOST: return row->code >= WORKTREE_ROW_BAD && row->code <= WORKTREE_ROW_AGAIN;
    case WORKTREE_ROW_IS_THERE: return row->code == WORKTREE_ROW_SAME;
    default: return true;
    }
}

bool worktree_row_said_holds(const unsigned char *payload, const worktree_texts *texts) {
    worktree_row_said row;
    memcpy(&row, payload, sizeof row);
    return worktree_path_holds(texts->parts[WORKTREE_ROW_PATH]) && worktree_is_there(row.digest) == (row.last != 0) &&
           row_may_close(&row) && row_texts_hold(&row) && row_code_holds(&row);
}

bool worktree_moved_holds(const unsigned char *payload, const worktree_texts *texts) {
    worktree_moved moved;
    memcpy(&moved, payload, sizeof moved);
    (void)texts;
    return moved.from_version != moved.to_version && worktree_is_there(moved.digest) &&
           (uint64_t)moved.clashes + moved.chosen <= moved.both_changed;
}

bool worktree_edit_judged_holds(const unsigned char *payload, const worktree_texts *texts) {
    worktree_edit_judged judged;
    memcpy(&judged, payload, sizeof judged);
    bool counts = judged.result == WORKTREE_EDIT_COUNTS;
    (void)texts;
    if ((judged.reason == 0) != counts || worktree_is_there(judged.digest) != counts) return false;
    return counts ? judged.version != 0 && judged.piece == 0 : judged.same == 0;
}

bool worktree_fitted_holds(const unsigned char *payload, const worktree_texts *texts) {
    worktree_fitted fitted;
    memcpy(&fitted, payload, sizeof fitted);
    bool fits = fitted.result == WORKTREE_FITS;
    bool clashes = fitted.clashes != 0 || fitted.rows_lost != 0;
    if (worktree_is_there(fitted.digest) != fits) return false;
    if ((fitted.reason != 0) != (fitted.result == WORKTREE_FIT_NOT_KNOWN)) return false;
    if (clashes != (fitted.result == WORKTREE_FIT_CLASHES) || (fitted.paths != 0 && !clashes)) return false;
    return worktree_paths_hold(texts->parts[WORKTREE_FITTED_PATHS], fitted.paths);
}
