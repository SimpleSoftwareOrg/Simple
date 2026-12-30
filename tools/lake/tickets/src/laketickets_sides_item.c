#include <string.h>

#include "lib/base/core/parse.h"
#include "tools/lake/tickets/laketickets_sides.h"

static bool is_lower_hex(char sign) {
    return (sign >= '0' && sign <= '9') || (sign >= 'a' && sign <= 'f');
}

static bool read_digest(const json_value_t *node, uint8_t digest[LAKETICKETS_DIGEST_BYTES]) {
    core_str_t text = {NULL, 0};
    if (!json_get_str(node, &text) || text.len != LAKETICKETS_DIGEST_BYTES * 2) return false;
    for (uint32_t index = 0; index < LAKETICKETS_DIGEST_BYTES; index++) {
        char high = text.ptr[index * 2];
        char low = text.ptr[index * 2 + 1];
        if (!is_lower_hex(high) || !is_lower_hex(low)) return false;
        digest[index] = (uint8_t)((core_parse_hex_nibble(high) << 4) | core_parse_hex_nibble(low));
    }
    return true;
}

static bool read_state(const json_value_t *node, bool *is_closed) {
    core_str_t text = {NULL, 0};
    if (!json_get_str(node, &text)) return false;
    if (core_str_eq(text, (core_str_t){"open", 4})) {
        *is_closed = false;
        return true;
    }
    if (core_str_eq(text, (core_str_t){"closed", 6})) {
        *is_closed = true;
        return true;
    }
    return false;
}

static bool read_ref(const json_value_t *node, core_str_t *out, bool allow_null) {
    core_str_t text = {NULL, 0};
    if (allow_null && json_type(node) == JSON_NULL) {
        *out = (core_str_t){NULL, 0};
        return true;
    }
    if (!json_get_str(node, &text) || core_str_find(text, (core_str_t){"#", 1}) == CORE_NPOS) return false;
    *out = text;
    return true;
}

static bool read_waits(const json_value_t *node, laketickets_face *face) {
    size_t count = json_len(node);
    if (json_type(node) != JSON_ARRAY || count > FMTISSUE_NUMBERS) return false;
    face->wait_count = 0;
    for (size_t index = 0; index < count; index++) {
        if (!read_ref(json_at(node, index), &face->waits[index], false)) return false;
        face->wait_count++;
    }
    return true;
}

static bool read_boxes(const json_value_t *node, laketickets_face *face) {
    uint64_t open_count = 0;
    uint64_t ticked_count = 0;
    if (!json_get_u64(json_obj_get(node, (core_str_t){"boxes_open", 10}), &open_count)) return false;
    if (!json_get_u64(json_obj_get(node, (core_str_t){"boxes_ticked", 12}), &ticked_count)) return false;
    if (open_count > UINT32_MAX || ticked_count > UINT32_MAX) return false;
    face->boxes_open = (uint32_t)open_count;
    face->boxes_ticked = (uint32_t)ticked_count;
    return true;
}

static bool read_face(const json_value_t *node, laketickets_face *face) {
    if (json_type(node) != JSON_OBJECT) return false;
    if (!read_state(json_obj_get(node, (core_str_t){"state", 5}), &face->is_closed)) return false;
    if (!json_get_str(json_obj_get(node, (core_str_t){"title", 5}), &face->title)) return false;
    if (!read_digest(json_obj_get(node, (core_str_t){"sha256", 6}), face->digest)) return false;
    if (!read_ref(json_obj_get(node, (core_str_t){"parent", 6}), &face->parent, true)) return false;
    if (!read_waits(json_obj_get(node, (core_str_t){"waits_for", 9}), face)) return false;
    return read_boxes(node, face);
}

static bool read_number(const json_value_t *node, uint32_t *number) {
    uint64_t value = 0;
    if (json_type(node) == JSON_NULL) {
        *number = 0;
        return true;
    }
    if (!json_get_u64(node, &value) || value == 0 || value > UINT32_MAX) return false;
    *number = (uint32_t)value;
    return true;
}

static bool read_closed(const json_value_t *node, uint64_t *closed) {
    uint64_t value = 0;
    if (json_type(node) == JSON_NULL) {
        *closed = 0;
        return true;
    }
    if (!json_get_u64(node, &value) || value == 0) return false;
    *closed = value;
    return true;
}

static bool read_times(const json_value_t *root, laketickets_item *item) {
    if (!json_get_u64(json_obj_get(root, (core_str_t){"item", 4}), &item->item) || item->item == 0) return false;
    if (!json_get_u64(json_obj_get(root, (core_str_t){"made", 4}), &item->made)) return false;
    if (!json_get_u64(json_obj_get(root, (core_str_t){"changed", 7}), &item->changed)) return false;
    return read_closed(json_obj_get(root, (core_str_t){"closed", 6}), &item->closed);
}

static bool read_faces(const json_value_t *root, laketickets_item *item) {
    const json_value_t *was_node = json_obj_get(root, (core_str_t){"was", 3});
    if (!read_face(json_obj_get(root, (core_str_t){"now", 3}), &item->now)) return false;
    if ((item->closed != 0) != item->now.is_closed) return false;
    if (item->number == 0) return json_type(was_node) == JSON_NULL;
    return read_face(was_node, &item->was);
}

static bool read_header(const json_value_t *root, laketickets_item *item) {
    if (json_type(root) != JSON_OBJECT) return false;
    if (!json_get_str(json_obj_get(root, (core_str_t){"project", 7}), &item->project)) return false;
    if (item->project.len == 0 || item->project.len > LAKETICKETS_NAME_BYTES) return false;
    if (!read_number(json_obj_get(root, (core_str_t){"number", 6}), &item->number)) return false;
    return read_times(root, item);
}

bool laketickets_item_read(laketickets_item *item, core_str_t line) {
    json_limits_t limits = {8, LAKETICKETS_SIDES_LINE_BYTES, LAKETICKETS_SIDES_LINE_BYTES, LAKETICKETS_SIDES_VALUES_MOST};
    const json_value_t *root = NULL;
    if (item == NULL || (line.ptr == NULL && line.len > 0)) return false;
    item->project = (core_str_t){NULL, 0};
    memset(&item->now, 0, sizeof item->now);
    memset(&item->was, 0, sizeof item->was);
    if (!core_arena_init(&item->arena, item->bytes, sizeof item->bytes)) return false;
    if (json_parse(&item->arena, line, &limits, (json_output_t){&root, NULL}) != JSON_OK) return false;
    if (!read_header(root, item)) return false;
    return read_faces(root, item);
}
