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

static landorder_fault landorder_one_row(landorder_walk *walk, const landorder_part *part, size_t base) {
    landorder_fault fault = LANDORDER_FINE;
    for (size_t place = 0; place < part->field_count && fault == LANDORDER_FINE; place++) {
        fault = walk->line(walk, &part->fields[place], base + part->fields[place].offset);
    }
    return fault;
}

static bool landorder_has_inside(const landorder_shape *shape, size_t place) {
    return place + 1u < shape->part_count && shape->parts[place + 1u].repeat == LANDORDER_INSIDE;
}

static landorder_fault landorder_inside_rows(landorder_walk *walk, const landorder_part *part, size_t base) {
    landorder_fault fault = LANDORDER_FINE;
    uint32_t count = landorder_rows_of(walk, part, base);
    for (uint32_t row = 0; row < count && fault == LANDORDER_FINE; row++) {
        fault = landorder_one_row(walk, part, base + part->rows_offset + row * part->row_bytes);
    }
    return fault;
}

static landorder_fault landorder_part_rows(landorder_walk *walk, size_t place) {
    const landorder_part *part = &walk->shape->parts[place];
    landorder_fault fault = LANDORDER_FINE;
    uint32_t count = landorder_rows_of(walk, part, 0);
    for (uint32_t row = 0; row < count && fault == LANDORDER_FINE; row++) {
        size_t base = part->rows_offset + row * part->row_bytes;
        fault = landorder_one_row(walk, part, base);
        if (fault == LANDORDER_FINE && landorder_has_inside(walk->shape, place)) {
            fault = landorder_inside_rows(walk, part + 1, base);
        }
    }
    return fault;
}

landorder_fault landorder_walk_lines(landorder_walk *walk) {
    landorder_fault fault = LANDORDER_FINE;
    for (size_t place = 0; place < walk->shape->part_count && fault == LANDORDER_FINE; place++) {
        if (walk->shape->parts[place].repeat != LANDORDER_INSIDE) {
            fault = landorder_part_rows(walk, place);
        }
    }
    return fault;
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
