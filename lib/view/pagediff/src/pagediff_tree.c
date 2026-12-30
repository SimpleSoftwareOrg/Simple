#include "lib/view/pagediff/src/pagediff_internal.h"

enum { TEMPLATE_MEMBERS = 2 };

typedef struct link_walk {
    pagediff_side *side;
    uint32_t parent;
    uint32_t place;
} link_walk;

static uint32_t tree_find_part(const pagediff_side *side, core_str_t name) {
    for (uint32_t index = 1; index <= side->part_count; index++) {
        if (core_str_eq(side->parts[index].name, name)) return index;
    }
    return 0;
}

static bool tree_attach(link_walk *walk, uint32_t target, bool is_template) {
    pagediff_side *side = walk->side;
    pagediff_part *parent = &side->parts[walk->parent];
    pagediff_part *child = &side->parts[target];
    uint32_t level = parent->level + (is_template ? 1u : 0u);
    if (child->is_reached) return pagediff_fail(side, PAGEDIFF_TWO_PLACES);
    if (level > PAGEDIFF_LISTS_MOST) return pagediff_fail(side, PAGEDIFF_TOO_MANY);
    child->is_reached = true;
    child->parent = walk->parent;
    child->place = walk->place;
    walk->place++;
    child->list = is_template ? walk->parent : parent->list;
    child->level = level;
    side->order[side->order_count] = target;
    side->order_count++;
    return true;
}

static bool tree_ref(link_walk *walk, uint32_t name_value, bool is_template) {
    pagediff_side *side = walk->side;
    uint32_t target;
    if (name_value == 0 || side->values[name_value].kind != JP_STRING) return pagediff_fail(side, PAGEDIFF_NOT_A_PAGE);
    target = tree_find_part(side, side->values[name_value].text);
    if (target == 0) return pagediff_fail(side, PAGEDIFF_NOT_A_PAGE);
    return tree_attach(walk, target, is_template);
}

static bool tree_link_template(link_walk *walk, uint32_t value) {
    pagediff_side *side = walk->side;
    uint32_t path = pagediff_child(side, value, pagediff_text_of("path"));
    uint32_t template_id = pagediff_child(side, value, pagediff_text_of("componentId"));
    if (path == 0 || side->values[path].kind != JP_STRING || template_id == 0) {
        return pagediff_fail(side, PAGEDIFF_NOT_A_PAGE);
    }
    side->parts[walk->parent].path = side->values[path].text;
    return tree_ref(walk, template_id, true);
}

static bool tree_link_parts(link_walk *walk, uint32_t value) {
    pagediff_side *side = walk->side;
    if (side->values[value].kind == JP_BEGIN_ARR) {
        uint32_t entry = side->values[value].first;
        while (entry != 0) {
            if (!tree_ref(walk, entry, false)) return false;
            entry = side->values[entry].next;
        }
        return true;
    }
    if (side->values[value].kind == JP_BEGIN_OBJ && side->values[value].count == TEMPLATE_MEMBERS) return tree_link_template(walk, value);
    return pagediff_fail(side, PAGEDIFF_NOT_A_PAGE);
}

static bool tree_link_list(link_walk *walk, core_str_t key, uint32_t list) {
    pagediff_side *side = walk->side;
    uint32_t row = side->parts[walk->parent].row;
    uint32_t item = side->values[list].first;
    while (item != 0) {
        uint32_t member = side->values[item].kind == JP_BEGIN_OBJ ? side->values[item].first : 0;
        while (member != 0) {
            if (pagediff_inner(row, key, side->values[member].key) == MOCKUP_PART && !tree_ref(walk, member, false)) return false;
            member = side->values[member].next;
        }
        item = side->values[item].next;
    }
    return true;
}

static bool tree_link_member(link_walk *walk, uint32_t member) {
    pagediff_side *side = walk->side;
    core_str_t key = side->values[member].key;
    mockup_kind kind;
    if (pagediff_is(key, "id")) return true;
    kind = pagediff_kind(side->parts[walk->parent].row, key);
    if (kind == MOCKUP_PART) return tree_ref(walk, member, false);
    if (kind == MOCKUP_PARTS) return tree_link_parts(walk, member);
    if (side->values[member].kind == JP_BEGIN_ARR) return tree_link_list(walk, key, member);
    return true;
}

void pagediff_link(pagediff_side *side) {
    uint32_t root = tree_find_part(side, pagediff_text_of("root"));
    if (root == 0) {
        pagediff_mark(side, PAGEDIFF_NO_ROOT);
        return;
    }
    side->parts[root].is_reached = true;
    side->order[side->order_count] = root;
    side->order_count++;
    for (uint32_t pos = 0; pos < side->order_count && side->state == PAGEDIFF_READ; pos++) {
        link_walk walk = {.side = side, .parent = side->order[pos], .place = 0};
        uint32_t member = side->values[side->parts[walk.parent].value].first;
        while (member != 0 && tree_link_member(&walk, member)) member = side->values[member].next;
    }
}

void pagediff_cursor_of(const pagediff_side *side, uint32_t part, pagediff_cursor *cursor) {
    uint32_t count = side->parts[part].level;
    uint32_t list = side->parts[part].list;
    *cursor = (pagediff_cursor){.count = count};
    for (uint32_t step = 0; step < count; step++) {
        cursor->lists[count - 1 - step] = list;
        list = side->parts[list].list;
    }
}

uint32_t pagediff_base(const pagediff_side *side, const pagediff_cursor *cursor) {
    return cursor->depth == 0 ? side->data : cursor->rows[cursor->depth - 1];
}

static uint32_t tree_first_row(pagediff_side *side, const pagediff_cursor *cursor) {
    uint32_t base = pagediff_base(side, cursor);
    core_str_t path = side->parts[cursor->lists[cursor->depth]].path;
    uint32_t found = pagediff_find(side, base, path);
    return found != 0 ? side->values[found].first : 0;
}

bool pagediff_next_row(pagediff_side *side, pagediff_cursor *cursor) {
    bool down = !cursor->started;
    cursor->started = true;
    for (;;) {
        if (down && cursor->depth == cursor->count) return true;
        if (!down && cursor->depth == 0) return false;
        if (side->work > PAGEDIFF_WORK_MOST) return pagediff_fail(side, PAGEDIFF_TOO_MANY);
        if (down) {
            cursor->rows[cursor->depth] = tree_first_row(side, cursor);
            cursor->depth++;
        } else {
            cursor->rows[cursor->depth - 1] = side->values[cursor->rows[cursor->depth - 1]].next;
        }
        side->work++;
        down = cursor->rows[cursor->depth - 1] != 0;
        if (!down) cursor->depth--;
    }
}

static void match_by_place(pagediff_side *agreed, pagediff_side *finished, uint32_t part_index) {
    pagediff_part *part = &agreed->parts[part_index];
    uint32_t parent_twin;
    if (part->twin != 0 || part->parent == 0) return;
    parent_twin = agreed->parts[part->parent].twin;
    if (parent_twin == 0) return;
    for (uint32_t pos = 0; pos < finished->order_count; pos++) {
        uint32_t other_index = finished->order[pos];
        pagediff_part *other = &finished->parts[other_index];
        if (other->twin == 0 && other->parent == parent_twin && other->place == part->place && other->row == part->row) {
            part->twin = other_index;
            other->twin = part_index;
            return;
        }
    }
}

void pagediff_match(pagediff_side *agreed, pagediff_side *finished) {
    for (uint32_t pos = 0; pos < agreed->order_count; pos++) {
        uint32_t part_index = agreed->order[pos];
        uint32_t other_index = tree_find_part(finished, agreed->parts[part_index].name);
        if (other_index != 0 && finished->parts[other_index].is_reached) {
            agreed->parts[part_index].twin = other_index;
            finished->parts[other_index].twin = part_index;
        }
    }
    for (uint32_t pos = 0; pos < agreed->order_count; pos++) match_by_place(agreed, finished, agreed->order[pos]);
}
