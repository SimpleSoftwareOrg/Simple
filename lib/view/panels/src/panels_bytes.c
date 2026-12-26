#include "lib/view/panels/src/panels_internal.h"

enum {
    PART_SIGNS = sizeof "{\"id\":\"\",\"component\":\"\"}," - 1,
    PROP_SIGNS = sizeof ",\"\":" - 1,
    ESCAPED_SIGN = 6,
    HEAD_BYTES = 512
};

size_t panels_head(core_str_t surface_id) {
    return HEAD_BYTES + surface_id.len * ESCAPED_SIGN;
}

size_t panels_bytes(const a2ui_view_surface_t *surface, size_t first) {
    size_t bytes = 0;
    for (size_t index = first; index < surface->comp_count; index++) {
        const a2ui_view_comp_t *part = &surface->mem.comps[index];
        bytes += PART_SIGNS + part->comp_id.len + part->type.len;
        for (size_t prop = part->prop_start; prop < part->prop_start + part->prop_count; prop++) {
            bytes += PROP_SIGNS + surface->mem.props[prop].key.len + surface->mem.props[prop].json.len;
        }
    }
    return bytes;
}

bool panels_has_long_value(const a2ui_view_surface_t *surface, size_t first) {
    size_t head = panels_head(surface->surface_id);
    for (size_t index = first; index < surface->data_count; index++) {
        if (head + surface->mem.data[index].json.len > A2UI_MAX_OUTBOUND_LINE) return true;
    }
    return false;
}
