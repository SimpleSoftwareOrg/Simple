#include "lib/fmt/landorder/tests/landorder_kit.h"

#include <stdlib.h>
#include <string.h>

#include "lib/fmt/landorder/src/landorder_walk.h"
#include "lib/sim/testfit/testfit.h"

enum {
    KIT_MESSAGE = 15000,
    KIT_ORDER = 100000,
    KIT_ANSWER = 60000,
    KIT_PATH = 300,
    KIT_FOLDERS = 2
};

typedef struct landorder_kit_limit {
    const char *mark;
    size_t most;
} landorder_kit_limit;

static char kit_names[LANDORDER_PLACE_BYTES];
static char kit_spaces[LANDORDER_PLACE_BYTES];
static char kit_blocks[KIT_ORDER];
static const char kit_zeros[] = "0000000000000000000000000000000000000000000000000000000000000000";
static const char kit_digits[] = "ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff";

core_str_t landorder_kit_write(landorder_kit_text *text, const landorder *order) {
    static const core_str_t none = {"", 0};
    if (!core_buf_init(&text->into, text->bytes, sizeof text->bytes) || landorder_write(&text->into, order) != LANDORDER_FINE) {
        return none;
    }
    return core_buf_str(&text->into);
}

core_str_t landorder_kit_change(landorder_kit_text *text, landorder_form form, const char *old, const char *fresh) {
    static const core_str_t none = {"", 0};
    core_str_t whole = core_str_from_cstr(landorder_kit_texts[form - LANDORDER_FORM_FIT]);
    core_str_t head;
    core_str_t tail;
    if (!core_str_split_once(whole, core_str_from_cstr(old), &head, &tail) || !core_buf_init(&text->into, text->bytes, sizeof text->bytes)) {
        return none;
    }
    core_buf_put_str(&text->into, head);
    core_buf_put_str(&text->into, core_str_from_cstr(fresh));
    core_buf_put_str(&text->into, tail);
    return core_buf_str(&text->into);
}

static void kit_put_number(char *into, const landorder_field *field, uint32_t number) {
    landorder_number both = {number, number};
    uint64_t wide = number == 0u ? 0u : UINT64_MAX;
    if (field->kind == LANDORDER_AS_CHANGE) {
        memcpy(into, &both, sizeof both);
    } else if (field->kind == LANDORDER_AS_LARGE) {
        memcpy(into, &wide, sizeof wide);
    } else {
        memcpy(into, &number, sizeof number);
    }
}

static bool kit_is_text(const landorder_field *field) {
    return field->kind == LANDORDER_AS_NAME || field->kind == LANDORDER_AS_TEXT || field->kind == LANDORDER_AS_HEX || field->kind == LANDORDER_AS_BLOCK;
}

static landorder_fault kit_small(landorder_walk *walk, const landorder_field *field, size_t offset) {
    core_str_t text = {field->kind == LANDORDER_AS_HEX ? kit_zeros : kit_names, 0};
    if (field->kind == LANDORDER_AS_HEX) {
        text.len = field->most;
    } else if (field->kind == LANDORDER_AS_NAME) {
        text.len = 1;
    }
    if (kit_is_text(field)) {
        memcpy(walk->fill + offset, &text, sizeof text);
    } else {
        kit_put_number(walk->fill + offset, field, field->kind == LANDORDER_AS_WORD ? 1u : 0u);
    }
    return LANDORDER_FINE;
}

static uint32_t kit_most(const landorder_walk *walk, const landorder_field *field) {
    static const landorder_kit_limit limits[] = {
        {"message", KIT_MESSAGE}, {"order", KIT_ORDER}, {"answer", KIT_ANSWER}, {"path", KIT_PATH}, {"folders", KIT_FOLDERS}};
    core_str_t mark = core_str_from_cstr(field->mark);
    size_t most = field->most;
    bool fixed = field->kind == LANDORDER_AS_HEX || walk->shape == landorder_shape_of(LANDORDER_FORM_AGREEMENT);
    for (size_t place = 0; place < sizeof limits / sizeof limits[0]; place++) {
        if (!fixed && core_str_eq(mark, core_str_from_cstr(limits[place].mark))) {
            most = limits[place].most;
        }
    }
    return testfit_u32(most);
}

static const char *kit_letters(const landorder_field *field) {
    if (field->kind == LANDORDER_AS_HEX) {
        return kit_digits;
    }
    if (field->kind == LANDORDER_AS_BLOCK) {
        return kit_blocks;
    }
    return field->kind == LANDORDER_AS_TEXT ? kit_spaces : kit_names;
}

static landorder_fault kit_large(landorder_walk *walk, const landorder_field *field, size_t offset) {
    uint32_t most = kit_most(walk, field);
    core_str_t text = {kit_letters(field), most};
    bool limited = field->kind == LANDORDER_AS_WORD || field->kind == LANDORDER_AS_COUNT;
    if (kit_is_text(field)) {
        memcpy(walk->fill + offset, &text, sizeof text);
    } else {
        kit_put_number(walk->fill + offset, field, limited ? most : UINT32_MAX);
    }
    return LANDORDER_FINE;
}

void landorder_kit_edge(landorder *order, landorder_form form, bool large) {
    landorder_walk walk = {.shape = landorder_shape_of(form)};
    const landorder_field *field;
    size_t offset;
    memset(kit_names, 'n', sizeof kit_names);
    memset(kit_spaces, ' ', sizeof kit_spaces);
    memset(kit_blocks, '\n', sizeof kit_blocks);
    memset(order, 0, sizeof *order);
    order->form = form;
    walk.fill = (char *)order + walk.shape->offset;
    walk.record = walk.fill;
    landorder_walk_start(&walk);
    while (landorder_walk_next(&walk, &field, &offset)) {
        landorder_fault fault = large ? kit_large(&walk, field, offset) : kit_small(&walk, field, offset);
        if (fault != LANDORDER_FINE) abort();
    }
}
