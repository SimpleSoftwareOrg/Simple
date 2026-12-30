#include "lib/ds/landline/tests/landline_model.h"

#include <string.h>

enum { KINDS_OF_REPAIR = 3 };

static uint32_t place_in(const landline_model_change *changes, uint32_t count, uint32_t seat) {
    uint32_t index = 0;
    while (index < count && changes[index].seat != seat) index++;
    return index;
}

static void arrange_part(landline_model *model, uint32_t *total, bool held) {
    for (uint32_t step = 0; step < KINDS_OF_REPAIR; step++) {
        for (uint32_t index = 0; index < model->count; index++) {
            const landline_model_change *change = &model->joined[index];
            if (change->held != held || change->repair != KINDS_OF_REPAIR - 1u - step) continue;
            model->order[*total] = *change;
            (*total)++;
        }
    }
}

static void arrange(landline_model *model) {
    uint32_t total = 0;
    arrange_part(model, &total, false);
    model->waiting = total;
    arrange_part(model, &total, true);
}

static void drop(landline_model *model, uint32_t seat) {
    uint32_t index = place_in(model->joined, model->count, seat);
    model->count--;
    for (; index < model->count; index++) model->joined[index] = model->joined[index + 1u];
}

static void insert(landline_model *model, const landline_model_change *change, uint32_t place) {
    for (uint32_t index = model->count; index > place; index--) model->joined[index] = model->joined[index - 1u];
    model->joined[place] = *change;
    model->count++;
}

static void release(landline_model *model) {
    arrange(model);
    for (uint32_t index = model->waiting; index < model->count; index++) {
        landline_model_change change = model->order[index];
        if (place_in(model->joined, model->count, change.blocker) != model->count) continue;
        drop(model, change.seat);
        change.held = false;
        insert(model, &change, model->count);
    }
}

static uint32_t depth_of(const landline_model *model, const landline_model_build *build) {
    uint32_t depth;
    if (build->main_number != model->main_number || build->count < model->landed_count) return LANDLINE_MODEL_NOT_CURRENT;
    depth = build->count - model->landed_count;
    if (depth > model->waiting) return LANDLINE_MODEL_NOT_CURRENT;
    for (uint32_t index = 0; index < build->count; index++) {
        uint32_t seat = index < model->landed_count ? model->landed[index] : model->order[index - model->landed_count].seat;
        if (build->seats[index] != seat) return LANDLINE_MODEL_NOT_CURRENT;
    }
    return depth;
}

uint32_t landline_model_tried(const landline_model *model) {
    uint32_t tried = 0;
    for (uint32_t index = 0; index < model->build_count; index++) {
        const landline_model_build *build = &model->builds[index];
        uint32_t depth = depth_of(model, build);
        bool counts = build->how == LANDLINE_RUNNING || build->how == LANDLINE_DONE;
        if (counts && depth != LANDLINE_MODEL_NOT_CURRENT && depth > tried) tried = depth;
    }
    return tried;
}

static landline_rc join(landline_model *model, const landline_fact *fact) {
    landline_model_change change = {.seat = fact->seat, .change = fact->change, .repair = fact->repair, .alone = fact->alone};
    if (fact->repair >= KINDS_OF_REPAIR) return LANDLINE_UNKNOWN_FACT;
    if (model->landing != 0) return LANDLINE_LANDING_OPEN;
    if (fact->seat <= model->newest_seat) return LANDLINE_SEAT_USED;
    for (uint32_t index = 0; index < model->count; index++) {
        if (model->joined[index].change == fact->change) return LANDLINE_CHANGE_WAITS;
    }
    if (model->count == LANDLINE_CHANGES) return LANDLINE_FULL;
    model->newest_seat = fact->seat;
    insert(model, &change, model->count);
    return LANDLINE_APPLIED;
}

static landline_rc leave(landline_model *model, const landline_fact *fact) {
    if (model->landing != 0) return LANDLINE_LANDING_OPEN;
    if (place_in(model->joined, model->count, fact->seat) == model->count) return LANDLINE_NO_SUCH_SEAT;
    drop(model, fact->seat);
    release(model);
    return LANDLINE_APPLIED;
}

static landline_rc open_landing(landline_model *model, const landline_fact *fact) {
    if (model->landing != 0) return LANDLINE_LANDING_OPEN;
    if (model->main_number == 0 || fact->depth == 0 || fact->depth > model->waiting) return LANDLINE_NO_SUCH_STACK;
    model->landing = fact->depth;
    return LANDLINE_APPLIED;
}

static landline_rc land(landline_model *model, const landline_fact *fact) {
    if (model->landing == 0) return LANDLINE_NO_LANDING;
    if (model->landing != fact->depth) return LANDLINE_OTHER_DIGEST;
    for (uint32_t index = 0; index < fact->depth; index++) {
        model->landed[model->landed_count] = model->order[index].seat;
        model->landed_count++;
        drop(model, model->order[index].seat);
    }
    model->landing = 0;
    model->marks = 0;
    release(model);
    return LANDLINE_APPLIED;
}

static landline_rc refuse(landline_model *model, const landline_fact *fact) {
    if (model->landing == 0) return LANDLINE_NO_LANDING;
    if (model->landing != fact->depth) return LANDLINE_OTHER_DIGEST;
    model->landing = 0;
    return LANDLINE_APPLIED;
}

static landline_rc move_main(landline_model *model, const landline_fact *fact) {
    if (fact->main_number <= model->main_number) return LANDLINE_OLD_MAIN;
    model->main_number = fact->main_number;
    model->landed_count = 0;
    model->landing = 0;
    model->marks = 0;
    return LANDLINE_APPLIED;
}

static uint32_t count_marks(uint32_t marks) {
    uint32_t count = 0;
    for (; marks != 0; marks >>= 1) count += marks & 1u;
    return count;
}

static landline_rc mark(landline_model *model, const landline_fact *fact) {
    uint32_t bit = UINT32_C(1) << fact->check;
    if ((model->marks & bit) != 0) return LANDLINE_ALREADY_MARKED;
    if (count_marks(model->marks) == LANDLINE_MARKS) return LANDLINE_MARKS_FULL;
    model->marks |= bit;
    return LANDLINE_APPLIED;
}

static landline_rc unmark(landline_model *model, const landline_fact *fact) {
    uint32_t bit = UINT32_C(1) << fact->check;
    if ((model->marks & bit) == 0) return LANDLINE_NOT_MARKED;
    model->marks &= ~bit;
    return LANDLINE_APPLIED;
}

static uint32_t row_for(const landline_model *model, uint32_t depth) {
    uint32_t oldest = LANDLINE_BUILDS;
    for (uint32_t index = 0; index < model->build_count; index++) {
        uint32_t present = depth_of(model, &model->builds[index]);
        if (present == depth) return index;
        if (present != LANDLINE_MODEL_NOT_CURRENT) continue;
        if (oldest == LANDLINE_BUILDS || model->builds[index].number < model->builds[oldest].number) oldest = index;
    }
    return model->build_count < LANDLINE_BUILDS ? model->build_count : oldest;
}

static void remember_stack(const landline_model *model, landline_model_build *build, uint32_t depth) {
    build->main_number = model->main_number;
    build->count = model->landed_count + depth;
    memcpy(build->seats, model->landed, model->landed_count * sizeof build->seats[0]);
    for (uint32_t index = 0; index < depth; index++) build->seats[model->landed_count + index] = model->order[index].seat;
}

static landline_rc start_build(landline_model *model, const landline_fact *fact) {
    uint32_t row;
    if (fact->build <= model->newest_build) return LANDLINE_BUILD_KNOWN;
    if (model->main_number == 0 || fact->depth > model->waiting) return LANDLINE_NO_SUCH_STACK;
    row = row_for(model, fact->depth);
    if (row == LANDLINE_BUILDS) return LANDLINE_BUILDS_FULL;
    if (row == model->build_count) model->build_count++;
    model->newest_build = fact->build;
    model->builds[row].number = fact->build;
    model->builds[row].how = LANDLINE_RUNNING;
    remember_stack(model, &model->builds[row], fact->depth);
    return LANDLINE_APPLIED;
}

static landline_rc end_build(landline_model *model, const landline_fact *fact) {
    if (fact->how == LANDLINE_RUNNING || fact->how > LANDLINE_VOID) return LANDLINE_UNKNOWN_FACT;
    for (uint32_t index = 0; index < model->build_count; index++) {
        if (model->builds[index].number != fact->build) continue;
        if (model->builds[index].how != LANDLINE_RUNNING) return LANDLINE_BUILD_OVER;
        model->builds[index].how = fact->how;
        return LANDLINE_APPLIED;
    }
    return LANDLINE_NO_SUCH_BUILD;
}

static landline_rc hold(landline_model *model, const landline_fact *fact) {
    uint32_t index = place_in(model->order, model->count, fact->seat);
    landline_model_change *change;
    if (model->landing != 0) return LANDLINE_LANDING_OPEN;
    if (index == model->count) return LANDLINE_NO_SUCH_SEAT;
    if (index >= model->waiting) return LANDLINE_HELD_ALREADY;
    if (place_in(model->order, model->count, fact->other_seat) >= index) return LANDLINE_NOT_AHEAD;
    change = &model->joined[place_in(model->joined, model->count, fact->seat)];
    change->held = true;
    change->blocker = fact->other_seat;
    return LANDLINE_APPLIED;
}

static landline_rc put_first(landline_model *model, const landline_fact *fact) {
    uint32_t index = place_in(model->order, model->count, fact->seat);
    uint32_t tried = landline_model_tried(model);
    uint32_t first = 0;
    landline_model_change change;
    if (model->landing != 0) return LANDLINE_LANDING_OPEN;
    if (index == model->count) return LANDLINE_NO_SUCH_SEAT;
    if (index >= model->waiting) return LANDLINE_HELD_ALREADY;
    if (index < tried) return LANDLINE_IS_TRIED;
    change = model->order[index];
    while (first < tried || model->order[first].repair > change.repair) first++;
    if (first == index) return LANDLINE_FIRST_ALREADY;
    drop(model, change.seat);
    insert(model, &change, place_in(model->joined, model->count, model->order[first].seat));
    return LANDLINE_APPLIED;
}

typedef landline_rc (*model_rule)(landline_model *model, const landline_fact *fact);

static const model_rule rules[] = {
    [LANDLINE_JOINED] = join,
    [LANDLINE_LEFT] = leave,
    [LANDLINE_LANDING] = open_landing,
    [LANDLINE_LANDED] = land,
    [LANDLINE_MAIN_MOVED] = move_main,
    [LANDLINE_MAIN_RED] = mark,
    [LANDLINE_MAIN_GREEN] = unmark,
    [LANDLINE_BUILD_STARTED] = start_build,
    [LANDLINE_BUILD_ENDED] = end_build,
    [LANDLINE_HELD] = hold,
    [LANDLINE_LANDING_REFUSED] = refuse,
    [LANDLINE_PUT_FIRST] = put_first,
};

landline_rc landline_model_apply(landline_model *model, const landline_fact *fact) {
    uint32_t kind = (uint32_t)fact->kind;
    landline_rc answer;
    if (kind >= sizeof rules / sizeof rules[0] || rules[kind] == NULL) return LANDLINE_UNKNOWN_FACT;
    answer = rules[kind](model, fact);
    arrange(model);
    return answer;
}

static bool same_changes(const landline_model *model, const landline *line) {
    for (uint32_t index = 0; index < model->count; index++) {
        const landline_model_change *change = &model->order[index];
        const landline_change *other = &line->changes[index];
        if (change->seat != other->seat || change->change != other->change || change->repair != other->repair) return false;
        if (change->alone != other->alone || change->blocker != other->blocker) return false;
    }
    return true;
}

static bool same_build(const landline_model *model, const landline_model_build *build, const landline *line) {
    uint32_t index = 0;
    uint32_t depth;
    while (index < LANDLINE_BUILDS && line->builds[index].number != build->number) index++;
    if (index == LANDLINE_BUILDS || line->builds[index].how != build->how) return false;
    if (!landline_depth_of(line, line->builds[index].digest, &depth)) depth = LANDLINE_MODEL_NOT_CURRENT;
    return depth == depth_of(model, build);
}

static bool same_marks(const landline_model *model, const landline *line) {
    uint32_t marks = 0;
    for (uint32_t index = 0; index < line->mark_count; index++) marks |= UINT32_C(1) << line->marks[index].check;
    return marks == model->marks && line->mark_count == count_marks(marks);
}

bool landline_model_agrees(const landline_model *model, const landline *line) {
    if (model->landed_count + LANDLINE_CHANGES > LANDLINE_MODEL_SEATS) return false;
    if (model->count != line->count || model->waiting != landline_waiting(line) || !same_changes(model, line)) return false;
    if (model->landing != line->landing || model->main_number != line->main_number || !same_marks(model, line)) return false;
    for (uint32_t index = 0; index < model->build_count; index++) {
        if (!same_build(model, &model->builds[index], line)) return false;
    }
    return true;
}
