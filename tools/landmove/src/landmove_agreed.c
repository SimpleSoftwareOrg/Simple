#include <string.h>

#include "tools/landmove/src/landmove_internal.h"

static landmove_step *step_of(landmove_room *room, landorder_number change) {
    for (uint32_t index = 0u; index < room->step_count; index++) {
        landmove_step *step = &room->steps[index];
        if (step->change.change == change.change && step->change.version == change.version) return step;
    }
    return NULL;
}

static bool same_reader(const landorder_agreement *left, const landorder_agreement *right) {
    bool same_run = left->run == right->run && left->run_cluster == right->run_cluster && left->run_epoch == right->run_epoch;
    return (left->run != 0u && same_run) || (left->who != 0u && left->who == right->who);
}

static bool read_before(const landorder_move *move, uint32_t index) {
    const landorder_agreement *row = &move->agreement[index];
    for (uint32_t other = 0u; other < index; other++) {
        const landorder_agreement *former = &move->agreement[other];
        bool same_change = former->agreement.change == row->agreement.change && former->agreement.version == row->agreement.version;
        if (same_change && former->kind == LANDORDER_KIND_READER && same_reader(former, row)) return true;
    }
    return false;
}

static bool kind_counts(landmove_room *room, const landorder_agreement *row) {
    if (row->kind == LANDORDER_KIND_TAKEN_BACK_BY_RULE || row->undoes != 0u) {
        return landmove_no_change(room, LANDMOVE_WONT_NOT_THAT_UNDOING, row->agreement, "an agreement to take a landing back is not used here");
    }
    if (row->kind == LANDORDER_KIND_BREAK || row->folders != 0u) {
        return landmove_no_change(room, LANDMOVE_WONT_YES_MISSING, row->agreement, "an agreement that folders may break is not used here");
    }
    if (row->kind == LANDORDER_KIND_READ_AFTER) {
        return landmove_no_change(room, LANDMOVE_WONT_YES_MISSING, row->agreement, "a reading after the landing is no agreement to it");
    }
    if (row->who == 0u && row->run == 0u) return landmove_no_change(room, LANDMOVE_WONT_YES_MISSING, row->agreement, "an agreement is by nobody");
    if (row->kind != LANDORDER_KIND_PROTECTED_FILE || row->settled != 0u) return true;
    return landmove_no_change(room, LANDMOVE_WONT_YES_MISSING, row->agreement, "the yes of an owner has no question behind it");
}

static bool take_agreement(landmove_room *room, uint32_t index) {
    const landorder_move *move = &room->order.content.move;
    const landorder_agreement *row = &move->agreement[index];
    landmove_step *step = step_of(room, row->agreement);
    gitrun_id commit;
    if (!kind_counts(room, row)) return false;
    if (step == NULL) {
        return landmove_no_change(room, LANDMOVE_WONT_NOT_WHAT_WAS_READ, row->agreement, "an agreement is for a change or a version that does not land");
    }
    if (!gitrun_id_from(row->commit, &commit)) return landmove_no(room, LANDMOVE_WONT_ORDER_TEXT, "an id is not an id");
    if (step->agreed.hex[0] != '\0' && !landmove_same_id(&step->agreed, &commit)) {
        return landmove_no_change(room, LANDMOVE_WONT_NOT_WHAT_WAS_READ, row->agreement, "its agreements are for different commits");
    }
    step->agreed = commit;
    if (row->kind == LANDORDER_KIND_PROTECTED_FILE) step->owner = true;
    if (row->kind == LANDORDER_KIND_READER && !read_before(move, index)) step->readers += 1u;
    return true;
}

bool landmove_agreed(landmove_env *env) {
    landmove_room *room = env->room;
    for (uint32_t index = 0u; index < room->order.content.move.agreements; index++) {
        if (!take_agreement(room, index)) return false;
    }
    for (uint32_t index = 0u; index < room->step_count; index++) {
        if (room->steps[index].readers != 0u) continue;
        return landmove_no_change(room, LANDMOVE_WONT_YES_MISSING, room->steps[index].change, "no reader agreed to it");
    }
    return true;
}
