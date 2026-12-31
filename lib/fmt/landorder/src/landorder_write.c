#include <string.h>

#include "lib/fmt/landorder/src/landorder_walk.h"

static void landorder_put_mark(core_buf_t *into, const char *mark) {
    core_buf_put_str(into, core_str_from_cstr(mark));
    core_buf_put_char(into, ' ');
}

static landorder_fault landorder_put_text(core_buf_t *into, const landorder_field *field, const char *from) {
    core_str_t text;
    landorder_fault fault;
    memcpy(&text, from, sizeof text);
    fault = landorder_check_text(field, text);
    if (fault != LANDORDER_FINE) {
        return fault;
    }
    if (field->kind == LANDORDER_AS_BLOCK) {
        core_buf_put_u64(into, text.len);
        core_buf_put_char(into, '\n');
    }
    core_buf_put_str(into, text);
    return LANDORDER_FINE;
}

static landorder_fault landorder_put_word(core_buf_t *into, const landorder_field *field, const char *from) {
    uint32_t word;
    memcpy(&word, from, sizeof word);
    if (word == 0u || word > field->most) {
        return LANDORDER_BAD_VALUE;
    }
    core_buf_put_str(into, core_str_from_cstr(field->words[word - 1u]));
    return LANDORDER_FINE;
}

static landorder_fault landorder_put_number(core_buf_t *into, const char *from) {
    uint32_t number;
    memcpy(&number, from, sizeof number);
    core_buf_put_u64(into, number);
    return LANDORDER_FINE;
}

static landorder_fault landorder_put_large(core_buf_t *into, const char *from) {
    uint64_t number;
    memcpy(&number, from, sizeof number);
    core_buf_put_u64(into, number);
    return LANDORDER_FINE;
}

static landorder_fault landorder_put_count(core_buf_t *into, const landorder_field *field, const char *from) {
    uint32_t count;
    memcpy(&count, from, sizeof count);
    return count > field->most ? LANDORDER_TOO_MANY : landorder_put_number(into, from);
}

static landorder_fault landorder_put_change(core_buf_t *into, const char *from) {
    landorder_number number;
    memcpy(&number, from, sizeof number);
    core_buf_put_u64(into, number.change);
    core_buf_put_char(into, '.');
    core_buf_put_u64(into, number.version);
    return LANDORDER_FINE;
}

static landorder_fault landorder_put_value(core_buf_t *into, const landorder_field *field, const char *from) {
    switch (field->kind) {
        case LANDORDER_AS_WORD:
            return landorder_put_word(into, field, from);
        case LANDORDER_AS_NUMBER:
            return landorder_put_number(into, from);
        case LANDORDER_AS_LARGE:
            return landorder_put_large(into, from);
        case LANDORDER_AS_CHANGE:
            return landorder_put_change(into, from);
        case LANDORDER_AS_COUNT:
            return landorder_put_count(into, field, from);
        case LANDORDER_AS_BLOCK:
        case LANDORDER_AS_NAME:
        case LANDORDER_AS_TEXT:
        case LANDORDER_AS_HEX:
        default:
            return landorder_put_text(into, field, from);
    }
}

static landorder_fault landorder_put_line(landorder_walk *walk, const landorder_field *field, size_t offset) {
    landorder_fault fault;
    landorder_put_mark(walk->into, field->mark);
    fault = landorder_put_value(walk->into, field, walk->record + offset);
    core_buf_put_char(walk->into, '\n');
    return fault;
}

static landorder_fault landorder_put_lines(landorder_walk *walk) {
    const landorder_field *field;
    size_t offset;
    landorder_fault fault = LANDORDER_FINE;
    landorder_walk_start(walk);
    while (fault == LANDORDER_FINE && landorder_walk_next(walk, &field, &offset)) {
        fault = landorder_put_line(walk, field, offset);
    }
    return fault;
}

landorder_fault landorder_write(core_buf_t *into, const landorder *order) {
    landorder_walk walk = {.shape = landorder_shape_of(order->form), .into = into};
    size_t start = core_buf_len(into);
    landorder_fault fault;
    if (walk.shape == NULL) {
        return LANDORDER_UNKNOWN_FORM;
    }
    walk.record = (const char *)order + walk.shape->offset;
    core_buf_put_str(into, core_str_from_cstr(walk.shape->head));
    fault = landorder_put_lines(&walk);
    core_buf_put_str(into, core_str_from_cstr("end\n"));
    if (fault == LANDORDER_FINE && (core_buf_overflow(into) || core_buf_len(into) - start > LANDORDER_BYTES)) {
        fault = LANDORDER_TOO_LONG;
    }
    if (fault != LANDORDER_FINE) {
        core_buf_truncate(into, start);
    }
    return fault;
}

const char *landorder_fault_text(landorder_fault fault) {
    static const char *const names[] = {"fine", "unknown form", "cut off", "line unknown", "line missing",
                                        "line twice", "bad value", "too long", "too many", "text after end"};
    return fault <= LANDORDER_TEXT_AFTER_END ? names[fault] : "unknown fault";
}
