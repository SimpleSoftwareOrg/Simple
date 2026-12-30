#include <string.h>

#include "tools/lake/tickets/laketickets_sides.h"

static bool head_find(const laketickets_head *head, core_str_t name, uint32_t *found) {
    for (uint32_t index = 0; index < head->project_count; index++) {
        core_str_t held = {head->names[index], head->lengths[index]};
        if (core_str_eq(held, name)) {
            if (found != NULL) *found = index;
            return true;
        }
    }
    return false;
}

static bool read_entry(laketickets_head *head, const json_value_t *entry) {
    core_str_t name = {NULL, 0};
    uint64_t count = 0;
    uint32_t slot = head->project_count;
    if (json_type(entry) != JSON_OBJECT || json_len(entry) != 2) return false;
    if (!json_get_str(json_obj_get(entry, (core_str_t){"name", 4}), &name)) return false;
    if (!json_get_u64(json_obj_get(entry, (core_str_t){"count", 5}), &count)) return false;
    if (name.len == 0 || name.len > LAKETICKETS_NAME_BYTES || count > UINT32_MAX) return false;
    if (head_find(head, name, NULL)) return false;
    memcpy(head->names[slot], name.ptr, name.len);
    head->lengths[slot] = (uint32_t)name.len;
    head->said[slot] = (uint32_t)count;
    head->taken[slot] = 0;
    head->project_count++;
    return true;
}

static bool read_projects(laketickets_head *head, const json_value_t *list) {
    size_t count = json_len(list);
    if (json_type(list) != JSON_ARRAY || count == 0 || count > LAKETICKETS_PROJECTS_MOST) return false;
    for (size_t index = 0; index < count; index++) {
        if (!read_entry(head, json_at(list, index))) return false;
    }
    return true;
}

static laketickets_sides_code check_age(uint64_t made, uint64_t now) {
    if (made > now && made - now > LAKETICKETS_SIDES_AHEAD_MOST) return LAKETICKETS_SIDES_AHEAD;
    if (made < now && now - made > LAKETICKETS_SIDES_AGE_MOST) return LAKETICKETS_SIDES_OLD;
    return LAKETICKETS_SIDES_FINE;
}

laketickets_sides_code laketickets_head_read(laketickets_head *head, core_str_t line, uint64_t now) {
    json_limits_t limits = {8, LAKETICKETS_SIDES_LINE_BYTES, LAKETICKETS_SIDES_LINE_BYTES, LAKETICKETS_SIDES_VALUES_MOST};
    const json_value_t *root = NULL;
    uint64_t made = 0;
    if (head == NULL || (line.ptr == NULL && line.len > 0)) return LAKETICKETS_SIDES_BROKEN;
    head->project_count = 0;
    if (!core_arena_init(&head->arena, head->bytes, sizeof head->bytes)) return LAKETICKETS_SIDES_BROKEN;
    if (json_parse(&head->arena, line, &limits, (json_output_t){&root, NULL}) != JSON_OK) return LAKETICKETS_SIDES_BROKEN;
    if (json_type(root) != JSON_OBJECT || json_len(root) != 2) return LAKETICKETS_SIDES_BROKEN;
    if (!json_get_u64(json_obj_get(root, (core_str_t){"made", 4}), &made)) return LAKETICKETS_SIDES_BROKEN;
    if (!read_projects(head, json_obj_get(root, (core_str_t){"projects", 8}))) return LAKETICKETS_SIDES_BROKEN;
    return check_age(made, now);
}

laketickets_sides_code laketickets_head_take(laketickets_head *head, core_str_t name) {
    uint32_t slot = 0;
    if (head == NULL || !head_find(head, name, &slot)) return LAKETICKETS_SIDES_BROKEN;
    if (head->taken[slot] >= head->said[slot]) return LAKETICKETS_SIDES_BROKEN;
    head->taken[slot]++;
    return LAKETICKETS_SIDES_FINE;
}
