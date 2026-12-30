#include "lib/fmt/deskplan/names/desknames.h"
#include "lib/fmt/pagetree/src/pagetree_internal.h"

typedef struct pagetree_rect {
    int64_t left;
    int64_t top;
    int64_t right;
    int64_t bottom;
} pagetree_rect;

enum { PAGETREE_HALF_DIVISOR = 2 };

int32_t pagetree_half(int32_t length) {
    return length / PAGETREE_HALF_DIVISOR;
}

static pagetree_rect pagetree_box_rect(pagetree_box box) {
    int64_t left = (int64_t)box.left;
    int64_t top = (int64_t)box.top;
    return (pagetree_rect){left, top, left + (int64_t)box.width, top + (int64_t)box.height};
}

static bool pagetree_box_empty(pagetree_box box) {
    return box.width <= 0 || box.height <= 0;
}

static bool pagetree_rects_overlap(pagetree_rect first, pagetree_rect second) {
    return first.left < second.right && first.right > second.left &&
           first.top < second.bottom && first.bottom > second.top;
}

static bool pagetree_rect_inside(pagetree_rect outer, pagetree_rect inner) {
    return inner.left >= outer.left && inner.right <= outer.right &&
           inner.top >= outer.top && inner.bottom <= outer.bottom;
}

static pagetree_rect pagetree_screen(void) {
    return (pagetree_rect){0, 0, (int64_t)PAGETREE_SCREEN_WIDTH, (int64_t)PAGETREE_SCREEN_HEIGHT};
}

bool pagetree_box_visible(pagetree_box box) {
    return !pagetree_box_empty(box) && pagetree_rects_overlap(pagetree_box_rect(box), pagetree_screen());
}

bool pagetree_boxes_touch(pagetree_box first_box, pagetree_box second_box) {
    pagetree_rect first = pagetree_box_rect(first_box);
    pagetree_rect second = pagetree_box_rect(second_box);
    return first.left <= second.right && first.right >= second.left &&
           first.top <= second.bottom && first.bottom >= second.top;
}

static pagetree_outside pagetree_outside_side(pagetree_rect rect) {
    if (rect.bottom <= 0) {
        return PAGETREE_OUTSIDE_ABOVE;
    }
    if (rect.top >= (int64_t)PAGETREE_SCREEN_HEIGHT) {
        return PAGETREE_OUTSIDE_BELOW;
    }
    return PAGETREE_OUTSIDE_SIDE;
}

pagetree_find_result pagetree_place_box(pagetree_box box) {
    pagetree_rect rect = pagetree_box_rect(box);
    if (pagetree_box_empty(box)) {
        return (pagetree_find_result){PAGETREE_FIND_OUTSIDE, 0u, 0u, 0u, PAGETREE_OUTSIDE_NONE};
    }
    if (!pagetree_box_visible(box)) {
        return (pagetree_find_result){PAGETREE_FIND_OUTSIDE, 0u, 0u, 0u, pagetree_outside_side(rect)};
    }
    if (!pagetree_rect_inside(pagetree_screen(), rect)) {
        return (pagetree_find_result){PAGETREE_FIND_PARTLY_VISIBLE, 0u, 0u, 0u, PAGETREE_OUTSIDE_NONE};
    }
    uint32_t center_x = (uint32_t)(box.left + pagetree_half(box.width));
    uint32_t center_y = (uint32_t)(box.top + pagetree_half(box.height));
    return (pagetree_find_result){PAGETREE_FIND_FOUND, 0u, center_x, center_y, PAGETREE_OUTSIDE_NONE};
}

static bool pagetree_is_label(pagetree_role role) {
    return role == PAGETREE_ROLE_TEXT || role == PAGETREE_ROLE_IMAGE || role == PAGETREE_ROLE_HEADING;
}

static bool pagetree_is_own_label(const pagetree_item *target, const pagetree_item *other) {
    core_str_t name = {other->name, other->name_len};
    if (!pagetree_is_label(other->role) || (other->name_flags & (uint32_t)PAGETREE_NAME_OVERLONG) != 0u) {
        return false;
    }
    return name.len == 0u || desknames_same((core_str_t){target->name, target->name_len}, name);
}

static bool pagetree_is_own_part(pagetree_role target, pagetree_role other) {
    if (target == PAGETREE_ROLE_COMBO && (other == PAGETREE_ROLE_ENTRY || other == PAGETREE_ROLE_OPTION)) {
        return true;
    }
    return pagetree_is_label(other) || other == PAGETREE_ROLE_OTHER;
}

static bool pagetree_holds_center(pagetree_box target, pagetree_rect other) {
    int64_t center_x = (int64_t)target.left + (int64_t)pagetree_half(target.width);
    int64_t center_y = (int64_t)target.top + (int64_t)pagetree_half(target.height);
    return pagetree_rects_overlap(other, (pagetree_rect){center_x, center_y, center_x + 1, center_y + 1});
}

static bool pagetree_item_covers(const pagetree_item *target, const pagetree_item *other) {
    pagetree_rect below = pagetree_box_rect(target->box);
    pagetree_rect above = pagetree_box_rect(other->box);
    if (pagetree_box_empty(other->box) || !pagetree_rects_overlap(below, above)) {
        return false;
    }
    if (!pagetree_rect_inside(below, above)) {
        return true;
    }
    if (pagetree_rect_inside(above, below)) {
        return !pagetree_is_own_label(target, other);
    }
    return !pagetree_is_own_part(target->role, other->role) && pagetree_holds_center(target->box, above);
}

bool pagetree_is_covered(const pagetree_doc *doc, uint32_t target_index) {
    for (uint32_t index = target_index + 1u; index < doc->item_count; index++) {
        if (pagetree_item_covers(&doc->items[target_index], &doc->items[index])) {
            return true;
        }
    }
    return false;
}
