#include <stdbool.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/base/core/parse.h"
#include "lib/fmt/landorder/src/landorder_walk.h"

static const char landorder_last[] = "end";

static size_t landorder_place_of(const landorder_shape *shape, core_str_t mark) {
    size_t place = 1;
    for (size_t part = 0; part < shape->part_count; part++) {
        for (size_t field = 0; field < shape->parts[part].field_count; field++) {
            if (core_str_eq(mark, core_str_from_cstr(shape->parts[part].fields[field].mark))) {
                return place;
            }
            place++;
        }
    }
    return core_str_eq(mark, core_str_from_cstr(landorder_last)) ? place : 0u;
}

static landorder_fault landorder_wrong_line(const landorder_shape *shape, core_str_t found, core_str_t wanted) {
    size_t place = landorder_place_of(shape, found);
    if (place == 0u) {
        return LANDORDER_LINE_UNKNOWN;
    }
    return place < landorder_place_of(shape, wanted) ? LANDORDER_LINE_TWICE : LANDORDER_LINE_MISSING;
}

static landorder_fault landorder_next_line(landorder_walk *walk, const char *mark, bool with_value, core_str_t *value) {
    core_str_t line;
    core_str_t found;
    core_str_t rest;
    bool spaced;
    if (!core_str_split_once(walk->rest, core_str_from_cstr("\n"), &line, &rest)) {
        return LANDORDER_CUT_OFF;
    }
    spaced = core_str_split_once(line, core_str_from_cstr(" "), &found, value);
    if (!core_str_eq(found, core_str_from_cstr(mark))) {
        return landorder_wrong_line(walk->shape, found, core_str_from_cstr(mark));
    }
    if (spaced != with_value) {
        return LANDORDER_BAD_VALUE;
    }
    walk->rest = rest;
    return LANDORDER_FINE;
}

static bool landorder_number_of(core_str_t text, uint64_t most, uint64_t *number) {
    if (text.len > 1u && text.ptr[0] == '0') {
        return false;
    }
    return core_parse_u64(text, number) && *number <= most;
}

static uint32_t landorder_line_feeds(core_str_t block) {
    uint32_t count = 0;
    for (size_t place = 0; place < block.len; place++) {
        count += block.ptr[place] == '\n' ? 1u : 0u;
    }
    return count;
}

static landorder_fault landorder_block_size(const landorder_walk *walk, const landorder_field *field, core_str_t value, uint64_t *size) {
    if (!landorder_number_of(value, UINT64_MAX, size)) {
        return LANDORDER_BAD_VALUE;
    }
    if (*size > field->most) {
        return LANDORDER_TOO_LONG;
    }
    if (walk->rest.len <= *size) {
        return LANDORDER_CUT_OFF;
    }
    return walk->rest.ptr[*size] == '\n' ? LANDORDER_FINE : LANDORDER_BAD_VALUE;
}

static landorder_fault landorder_take_block(landorder_walk *walk, const landorder_field *field, core_str_t value, char *into) {
    core_str_t block = {walk->rest.ptr, 0};
    uint64_t size = 0;
    landorder_fault fault = landorder_block_size(walk, field, value, &size);
    if (fault != LANDORDER_FINE) {
        return fault;
    }
    block.len = size;
    walk->number += landorder_line_feeds(block) + 1u;
    walk->rest = (core_str_t){walk->rest.ptr + size + 1u, walk->rest.len - size - 1u};
    memcpy(into, &block, sizeof block);
    return LANDORDER_FINE;
}

static landorder_fault landorder_take_text(const landorder_field *field, core_str_t value, char *into) {
    memcpy(into, &value, sizeof value);
    return landorder_check_text(field, value);
}

static landorder_fault landorder_take_word(const landorder_field *field, core_str_t value, char *into) {
    for (uint32_t word = 1; word <= field->most; word++) {
        if (core_str_eq(value, core_str_from_cstr(field->words[word - 1u]))) {
            memcpy(into, &word, sizeof word);
            return LANDORDER_FINE;
        }
    }
    return LANDORDER_BAD_VALUE;
}

static landorder_fault landorder_take_large(core_str_t value, char *into) {
    uint64_t number = 0;
    if (!landorder_number_of(value, UINT64_MAX, &number)) {
        return LANDORDER_BAD_VALUE;
    }
    memcpy(into, &number, sizeof number);
    return LANDORDER_FINE;
}

static landorder_fault landorder_take_number(core_str_t value, char *into) {
    uint64_t number = 0;
    uint32_t small = 0;
    if (!landorder_number_of(value, UINT32_MAX, &number) || !core_narrow_u32(number, &small)) {
        return LANDORDER_BAD_VALUE;
    }
    memcpy(into, &small, sizeof small);
    return LANDORDER_FINE;
}

static landorder_fault landorder_take_count(const landorder_field *field, core_str_t value, char *into) {
    uint64_t number = 0;
    if (!landorder_number_of(value, UINT64_MAX, &number)) {
        return LANDORDER_BAD_VALUE;
    }
    if (number > field->most) {
        return LANDORDER_TOO_MANY;
    }
    return landorder_take_number(value, into);
}

static landorder_fault landorder_take_change(core_str_t value, char *into) {
    core_str_t change;
    core_str_t version;
    if (!core_str_split_once(value, core_str_from_cstr("."), &change, &version)
        || landorder_take_number(change, into + offsetof(landorder_number, change)) != LANDORDER_FINE) {
        return LANDORDER_BAD_VALUE;
    }
    return landorder_take_number(version, into + offsetof(landorder_number, version));
}

static landorder_fault landorder_take_value(const landorder_field *field, core_str_t value, char *into) {
    switch (field->kind) {
        case LANDORDER_AS_WORD:
            return landorder_take_word(field, value, into);
        case LANDORDER_AS_NUMBER:
            return landorder_take_number(value, into);
        case LANDORDER_AS_LARGE:
            return landorder_take_large(value, into);
        case LANDORDER_AS_CHANGE:
            return landorder_take_change(value, into);
        case LANDORDER_AS_COUNT:
            return landorder_take_count(field, value, into);
        case LANDORDER_AS_BLOCK:
        case LANDORDER_AS_NAME:
        case LANDORDER_AS_TEXT:
        case LANDORDER_AS_HEX:
        default:
            return landorder_take_text(field, value, into);
    }
}

static landorder_fault landorder_take_line(landorder_walk *walk, const landorder_field *field, size_t offset) {
    core_str_t value;
    char *into = walk->fill + offset;
    landorder_fault fault = landorder_next_line(walk, field->mark, true, &value);
    if (fault == LANDORDER_FINE) {
        fault = field->kind == LANDORDER_AS_BLOCK ? landorder_take_block(walk, field, value, into) : landorder_take_value(field, value, into);
    }
    if (fault == LANDORDER_FINE) {
        walk->number++;
    }
    return fault;
}

static landorder_fault landorder_take_head(landorder_walk *walk) {
    core_str_t head = core_str_from_cstr(walk->shape->head);
    if (!core_str_starts_with(walk->rest, head)) {
        return core_str_starts_with(head, walk->rest) ? LANDORDER_CUT_OFF : LANDORDER_UNKNOWN_FORM;
    }
    walk->rest = (core_str_t){walk->rest.ptr + head.len, walk->rest.len - head.len};
    walk->number++;
    return LANDORDER_FINE;
}

static landorder_fault landorder_take_end(landorder_walk *walk) {
    core_str_t value;
    landorder_fault ended = landorder_next_line(walk, landorder_last, false, &value);
    if (ended != LANDORDER_FINE) {
        return ended;
    }
    walk->number++;
    return walk->rest.len == 0u ? LANDORDER_FINE : LANDORDER_TEXT_AFTER_END;
}

static landorder_fault landorder_take_lines(landorder_walk *walk) {
    const landorder_field *field;
    size_t offset;
    landorder_fault fault = LANDORDER_FINE;
    landorder_walk_start(walk);
    while (fault == LANDORDER_FINE && landorder_walk_next(walk, &field, &offset)) {
        fault = landorder_take_line(walk, field, offset);
    }
    return fault;
}

static landorder_fault landorder_take_all(landorder_walk *walk) {
    landorder_fault fault = landorder_take_head(walk);
    if (fault == LANDORDER_FINE) {
        fault = landorder_take_lines(walk);
    }
    return fault == LANDORDER_FINE ? landorder_take_end(walk) : fault;
}

landorder_refusal landorder_read(landorder *order, landorder_form form, core_str_t text) {
    landorder_walk walk = {.shape = landorder_shape_of(form), .rest = text, .number = 1};
    landorder_fault fault;
    memset(order, 0, sizeof *order);
    if (text.len > LANDORDER_BYTES) {
        return (landorder_refusal){LANDORDER_TOO_LONG, 0};
    }
    if (walk.shape == NULL) {
        return (landorder_refusal){LANDORDER_UNKNOWN_FORM, walk.number};
    }
    walk.fill = (char *)order + walk.shape->offset;
    walk.record = walk.fill;
    fault = landorder_take_all(&walk);
    if (fault != LANDORDER_FINE) {
        memset(order, 0, sizeof *order);
        return (landorder_refusal){fault, walk.number};
    }
    order->form = form;
    return (landorder_refusal){LANDORDER_FINE, 0};
}
