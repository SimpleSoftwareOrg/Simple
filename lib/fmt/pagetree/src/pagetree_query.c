#include <string.h>

#include "lib/fmt/deskplan/names/desknames.h"
#include "lib/fmt/pagetree/src/pagetree_internal.h"

bool pagetree_doc_usable(const pagetree_doc *doc) {
    return doc != NULL && doc->status == PAGETREE_OK && doc->finished;
}

bool pagetree_ask(const pagetree_doc *doc, uint32_t *ask_out) {
    if (!pagetree_doc_usable(doc) || ask_out == NULL) {
        return false;
    }
    *ask_out = doc->ask;
    return true;
}

bool pagetree_item_count(const pagetree_doc *doc, uint32_t *count_out) {
    if (!pagetree_doc_usable(doc) || count_out == NULL) {
        return false;
    }
    *count_out = doc->item_count;
    return true;
}

bool pagetree_item_info_get(const pagetree_doc *doc, uint32_t index, pagetree_item_info *info_out) {
    if (!pagetree_doc_usable(doc) || info_out == NULL || index >= doc->item_count) {
        return false;
    }
    const pagetree_item *item = &doc->items[index];
    memset(info_out, 0, sizeof *info_out);
    info_out->role = item->role;
    info_out->box = item->box;
    info_out->present_flags = item->present_flags;
    info_out->flags = item->flags;
    info_out->name_len = item->name_len;
    info_out->name_flags = item->name_flags;
    info_out->text_len = item->text_len;
    info_out->host_len = item->host_len;
    info_out->has_text = item->has_text;
    info_out->has_host = item->has_host;
    info_out->to_len = item->to_len;
    info_out->has_to = item->has_to;
    return true;
}

static bool pagetree_name_matches(const pagetree_item *item, core_str_t wanted) {
    uint32_t bad_flags = (uint32_t)PAGETREE_NAME_OVERLONG |
                         (uint32_t)PAGETREE_NAME_HIDDEN |
                         (uint32_t)PAGETREE_NAME_MIXED;
    if ((item->name_flags & bad_flags) != 0u) {
        return false;
    }
    return pagetree_name_equal((core_str_t){item->name, item->name_len}, wanted);
}

static bool pagetree_same_role_group(pagetree_role target_role, pagetree_role other_role) {
    bool target_click = target_role == PAGETREE_ROLE_BUTTON || target_role == PAGETREE_ROLE_LINK;
    if (target_click) {
        return other_role == PAGETREE_ROLE_BUTTON || other_role == PAGETREE_ROLE_LINK;
    }
    return other_role == target_role;
}

static bool pagetree_is_twin(const pagetree_item *target, const pagetree_item *other) {
    uint32_t padded = (uint32_t)PAGETREE_NAME_OVERLONG | (uint32_t)PAGETREE_NAME_HIDDEN;
    if (!pagetree_same_role_group(target->role, other->role)) {
        return false;
    }
    if ((other->name_flags & (uint32_t)PAGETREE_NAME_OVERLONG) != 0u) {
        return (other->name_flags & padded) == padded;
    }
    return desknames_same((core_str_t){target->name, target->name_len}, (core_str_t){other->name, other->name_len});
}

static bool pagetree_has_twin(const pagetree_doc *doc, uint32_t target_index) {
    for (uint32_t index = 0u; index < doc->item_count; index++) {
        if (index != target_index && pagetree_is_twin(&doc->items[target_index], &doc->items[index])) {
            return true;
        }
    }
    return false;
}

static pagetree_find_result pagetree_locate_target(const pagetree_doc *doc, uint32_t item_index) {
    const pagetree_item *item = &doc->items[item_index];
    bool is_enabled = (item->present_flags & (uint32_t)PAGETREE_FLAG_ENABLED) != 0u &&
                      (item->flags & (uint32_t)PAGETREE_FLAG_ENABLED) != 0u;
    if (!is_enabled) {
        return (pagetree_find_result){PAGETREE_FIND_DISABLED, item_index, 0u, 0u, PAGETREE_OUTSIDE_NONE};
    }
    pagetree_find_result result = pagetree_place_box(item->box);
    result.item = item_index;
    if (result.status == PAGETREE_FIND_FOUND && pagetree_is_covered(doc, item_index)) {
        return (pagetree_find_result){PAGETREE_FIND_COVERED, item_index, 0u, 0u, PAGETREE_OUTSIDE_NONE};
    }
    return result;
}

static uint32_t pagetree_count_matches(const pagetree_doc *doc, pagetree_role role, core_str_t wanted, uint32_t *first_out) {
    uint32_t found_count = 0u;
    for (uint32_t index = 0u; index < doc->item_count; index++) {
        if (doc->items[index].role == role && pagetree_name_matches(&doc->items[index], wanted)) {
            found_count++;
            *first_out = index;
        }
    }
    return found_count;
}

static pagetree_find_result pagetree_resolve_target(const pagetree_doc *doc, pagetree_role role, core_str_t name) {
    uint32_t found_index = 0u;
    uint32_t found_count = pagetree_count_matches(doc, role, name, &found_index);
    if (found_count == 0u) {
        return (pagetree_find_result){PAGETREE_FIND_NONE, 0u, 0u, 0u, PAGETREE_OUTSIDE_NONE};
    }
    if (found_count > 1u || pagetree_has_twin(doc, found_index)) {
        return (pagetree_find_result){PAGETREE_FIND_SEVERAL, 0u, 0u, 0u, PAGETREE_OUTSIDE_NONE};
    }
    return pagetree_locate_target(doc, found_index);
}

pagetree_find_result pagetree_find(const pagetree_doc *doc, pagetree_role role, core_str_t name) {
    pagetree_find_result result = {PAGETREE_FIND_UNUSABLE, 0u, 0u, 0u, PAGETREE_OUTSIDE_NONE};
    if (!pagetree_doc_usable(doc) || (uint32_t)role >= (uint32_t)PAGETREE_ROLE_COUNT) {
        return result;
    }
    if (name.ptr == NULL && name.len > 0u) {
        return result;
    }
    if (pagetree_name_equal(name, (core_str_t){NULL, 0u})) {
        result.status = PAGETREE_FIND_NONE;
        return result;
    }
    return pagetree_resolve_target(doc, role, name);
}

static bool pagetree_centre_is(int32_t start, int32_t length, uint32_t point) {
    return length > 0 && (int64_t)start + pagetree_half(length) == (int64_t)point;
}

pagetree_reach_status pagetree_reaches(const pagetree_doc *doc, uint32_t index, uint32_t point_x, uint32_t point_y) {
    if (!pagetree_doc_usable(doc) || index >= doc->item_count || !doc->has_at || doc->at_x != point_x ||
        doc->at_y != point_y) {
        return PAGETREE_REACH_NOT_KNOWN;
    }
    const pagetree_item *item = &doc->items[index];
    if (!pagetree_centre_is(item->box.left, item->box.width, point_x) ||
        !pagetree_centre_is(item->box.top, item->box.height, point_y)) {
        return PAGETREE_REACH_NOT_KNOWN;
    }
    return item->hit ? PAGETREE_REACH_YES : PAGETREE_REACH_COVERED;
}

static bool pagetree_host_list_valid(const pagetree_host_list *allowed_hosts) {
    if (allowed_hosts == NULL) {
        return true;
    }
    if (allowed_hosts->count > (size_t)PAGETREE_FRAME_HOSTS_MAX) {
        return false;
    }
    for (size_t index = 0u; index < allowed_hosts->count; index++) {
        if (allowed_hosts->hosts[index].ptr == NULL && allowed_hosts->hosts[index].len > 0u) {
            return false;
        }
    }
    return true;
}

static bool pagetree_host_in_list(core_str_t host, const pagetree_host_list *allowed_hosts) {
    if (allowed_hosts == NULL || !pagetree_host_valid(host)) {
        return false;
    }
    for (size_t index = 0u; index < allowed_hosts->count; index++) {
        core_str_t entry = allowed_hosts->hosts[index];
        if (pagetree_host_valid(entry) && core_str_eq(host, entry)) {
            return true;
        }
    }
    return false;
}

static bool pagetree_frame_allowed(const pagetree_item *frame, const pagetree_host_list *allowed_hosts,
                                   const pagetree_box *target) {
    if (!frame->has_host || !pagetree_host_in_list((core_str_t){frame->host, frame->host_len}, allowed_hosts)) {
        return false;
    }
    if (target == NULL || target->width <= 0 || target->height <= 0) {
        return false;
    }
    if (frame->box.width < 0 || frame->box.height < 0) {
        return false;
    }
    return !pagetree_boxes_touch(frame->box, *target);
}

static pagetree_blocker_result pagetree_check_frames(const pagetree_doc *doc,
                                                     const pagetree_host_list *allowed_hosts,
                                                     const pagetree_box *target) {
    for (uint32_t index = 0u; index < doc->item_count; index++) {
        if (doc->items[index].role == PAGETREE_ROLE_FRAME &&
            !pagetree_frame_allowed(&doc->items[index], allowed_hosts, target)) {
            return (pagetree_blocker_result){PAGETREE_BLOCKER_FRAME_UNREAD, index};
        }
    }
    return (pagetree_blocker_result){PAGETREE_BLOCKER_NONE, 0u};
}

pagetree_blocker_result pagetree_blocker(const pagetree_doc *doc, const pagetree_host_list *allowed_hosts,
                                         const pagetree_box *target) {
    if (!pagetree_doc_usable(doc) || !pagetree_host_list_valid(allowed_hosts)) {
        return (pagetree_blocker_result){PAGETREE_BLOCKER_UNUSABLE, 0u};
    }
    if (doc->password_seen) {
        return (pagetree_blocker_result){PAGETREE_BLOCKER_SIGN_IN, doc->password_item};
    }
    if (doc->challenge_seen) {
        return (pagetree_blocker_result){PAGETREE_BLOCKER_CHALLENGE, doc->challenge_item};
    }
    if (doc->dialog_seen) {
        return (pagetree_blocker_result){PAGETREE_BLOCK_DIALOG, doc->dialog_item};
    }
    return pagetree_check_frames(doc, allowed_hosts, target);
}
