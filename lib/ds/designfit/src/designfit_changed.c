#include <stddef.h>

#include "lib/ds/designfit/src/designfit_internal.h"

static void add_name(designfit_changes *changes, uint32_t name) {
    uint32_t place = changes->count;
    for (uint32_t old = 0; old < changes->count; old++) {
        if (changes->names[old] == name) return;
    }
    for (; place > 0 && changes->names[place - 1u] > name; place--) changes->names[place] = changes->names[place - 1u];
    changes->names[place] = name;
    changes->count++;
}

static bool same_part(const designfit_tree *left, uint32_t one, const designfit_tree *right, uint32_t two) {
    if (one == DESIGNFIT_NONE || two == DESIGNFIT_NONE) return one == two;
    return left->parts[one].name == right->parts[two].name;
}

static bool has_same_line(const designfit_tree *here, const designfit_line *line, const designfit_tree *there) {
    for (uint32_t place = 0; place < there->line_count; place++) {
        const designfit_line *far = &there->lines[place];
        if (far->event == line->event && far->way == line->way && far->layout == line->layout &&
            same_part(here, line->part, there, far->part) && same_part(here, line->partner, there, far->partner)) {
            return true;
        }
    }
    return false;
}

static bool has_same_part(const designfit_tree *here, uint32_t part, const designfit_tree *there) {
    for (uint32_t place = 0; place < there->part_count; place++) {
        if (same_part(here, part, there, place)) return true;
    }
    return false;
}

static void add_missing(const designfit_tree *here, const designfit_tree *there, designfit_changes *changes) {
    for (uint32_t place = 0; place < here->part_count; place++) {
        if (!has_same_part(here, place, there)) add_name(changes, here->parts[place].name);
    }
    for (uint32_t place = 0; place < here->line_count; place++) {
        const designfit_line *line = &here->lines[place];
        if (has_same_line(here, line, there)) continue;
        add_name(changes, here->parts[line->part].name);
        if (line->partner != DESIGNFIT_NONE) add_name(changes, here->parts[line->partner].name);
    }
}

bool designfit_changed(const designfit_tree *old, const designfit_tree *new, designfit_changes *changes) {
    if (changes == NULL) return false;
    changes->count = 0;
    if (!designfit_tree_valid(old) || !designfit_tree_valid(new)) return false;
    add_missing(old, new, changes);
    add_missing(new, old, changes);
    return true;
}
