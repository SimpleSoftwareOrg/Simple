#include "lib/fmt/landorder/src/landorder_walk.h"

#include <stdbool.h>
#include <string.h>

#include "lib/base/core/parse.h"

enum { LANDORDER_FIRST_PRINTED = 0x20, LANDORDER_DELETE = 0x7f };

static uint32_t landorder_rows_of(const landorder_walk *walk, const landorder_part *part, size_t base) {
    uint32_t count = 1;
    if (part->repeat != LANDORDER_ONCE) {
        memcpy(&count, walk->record + base + part->count_offset, sizeof count);
    }
    return count;
}

static bool landorder_has_inside(const landorder_shape *shape, size_t place) {
    return place + 1u < shape->part_count && shape->parts[place + 1u].repeat == LANDORDER_INSIDE;
}

static void landorder_enter_part(landorder_walk *walk) {
    while (walk->part < walk->shape->part_count && walk->shape->parts[walk->part].repeat == LANDORDER_INSIDE) {
        walk->part++;
    }
    if (walk->part >= walk->shape->part_count) return;
    walk->outer_row = 0;
    walk->field = 0;
    walk->in_inside = false;
    walk->outer_count = landorder_rows_of(walk, &walk->shape->parts[walk->part], 0);
}

static void landorder_advance_outer(landorder_walk *walk) {
    walk->in_inside = false;
    walk->field = 0;
    walk->outer_row++;
    if (walk->outer_row < walk->outer_count) return;
    walk->part++;
    landorder_enter_part(walk);
}

static void landorder_enter_inside(landorder_walk *walk, const landorder_part *outer, size_t base) {
    walk->in_inside = true;
    walk->outer_base = base;
    walk->inner_row = 0;
    walk->field = 0;
    walk->inner_count = landorder_rows_of(walk, outer + 1, base);
}

static bool landorder_emit_row(landorder_walk *walk, const landorder_part *part, size_t base,
                               const landorder_field **field, size_t *offset) {
    if (part->field_count == 0u) return false;
    walk->row_fields = part->fields;
    walk->row_field_count = part->field_count;
    walk->row_base = base;
    *field = &part->fields[0];
    *offset = base + (*field)->offset;
    walk->field = 1u;
    return true;
}

static bool landorder_next_inside(landorder_walk *walk, const landorder_field **field, size_t *offset) {
    const landorder_part *inner = &walk->shape->parts[walk->part + 1u];
    while (walk->inner_row < walk->inner_count) {
        size_t base = walk->outer_base + inner->rows_offset + walk->inner_row * inner->row_bytes;
        if (walk->field < inner->field_count && landorder_emit_row(walk, inner, base, field, offset)) return true;
        walk->field = 0;
        walk->inner_row++;
    }
    return false;
}

static bool landorder_step_outer(landorder_walk *walk, const landorder_field **field, size_t *offset) {
    const landorder_part *outer = &walk->shape->parts[walk->part];
    size_t base = outer->rows_offset + walk->outer_row * outer->row_bytes;
    if (walk->outer_row >= walk->outer_count) {
        walk->part++;
        landorder_enter_part(walk);
        return false;
    }
    if (walk->field < outer->field_count && landorder_emit_row(walk, outer, base, field, offset)) return true;
    if (landorder_has_inside(walk->shape, walk->part)) landorder_enter_inside(walk, outer, base);
    else landorder_advance_outer(walk);
    return false;
}

void landorder_walk_start(landorder_walk *walk) {
    walk->row_fields = NULL;
    walk->row_base = 0;
    walk->row_field_count = 0;
    walk->part = 0;
    walk->outer_row = 0;
    walk->outer_count = 0;
    walk->inner_row = 0;
    walk->inner_count = 0;
    walk->outer_base = 0;
    walk->field = 0;
    walk->in_inside = false;
    walk->started = false;
}

bool landorder_walk_step(landorder_walk *walk, const landorder_field **field, size_t *offset) {
    walk->row_field_count = 0;
    if (!walk->started) {
        walk->started = true;
        landorder_enter_part(walk);
    }
    while (walk->part < walk->shape->part_count) {
        if (walk->in_inside) {
            if (landorder_next_inside(walk, field, offset)) return true;
            landorder_advance_outer(walk);
        } else if (landorder_step_outer(walk, field, offset)) {
            return true;
        }
    }
    return false;
}

static bool landorder_hex(core_str_t text) {
    for (size_t place = 0; place < text.len; place++) {
        char digit = text.ptr[place];
        if (core_parse_hex_nibble(digit) < 0 || core_ascii_lower(digit) != digit) {
            return false;
        }
    }
    return true;
}

static bool landorder_plain(core_str_t text) {
    for (size_t place = 0; place < text.len; place++) {
        unsigned char byte = (unsigned char)text.ptr[place];
        if (byte < LANDORDER_FIRST_PRINTED || byte == LANDORDER_DELETE) {
            return false;
        }
    }
    return true;
}

landorder_fault landorder_check_text(const landorder_field *field, core_str_t text) {
    if (field->kind == LANDORDER_AS_HEX) {
        return text.len == field->most && landorder_hex(text) ? LANDORDER_FINE : LANDORDER_BAD_VALUE;
    }
    if (text.len > field->most) {
        return LANDORDER_TOO_LONG;
    }
    if (field->kind == LANDORDER_AS_BLOCK) {
        return LANDORDER_FINE;
    }
    if (field->kind == LANDORDER_AS_NAME && text.len == 0u) {
        return LANDORDER_BAD_VALUE;
    }
    return landorder_plain(text) ? LANDORDER_FINE : LANDORDER_BAD_VALUE;
}
