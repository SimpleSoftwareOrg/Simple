#include <stddef.h>
#include <string.h>

#include "lib/view/screensheet/src/screensheet_internal.h"

typedef struct screensheet_layer {
    const screenblock_table *blocks;
    const screensheet_shown *base;
    const screensheet *sheet;
    bool is_free;
} screensheet_layer;

const screenblock_row *screensheet_row_of(const screenblock_table *blocks, core_str_t name) {
    core_str_t block = {NULL, 0};
    if (screenline_copy_of(name, &block) == 0) return NULL;
    for (size_t index = 0; index < blocks->row_count; index++) {
        if (core_str_eq(block, core_str_from_cstr(blocks->rows[index].name))) return &blocks->rows[index];
    }
    return NULL;
}

bool screensheet_free_page(const screenblock_page *page, const screensheet *club) {
    return club == NULL && (page->sheet == NULL || page->sheet[0] == '\0');
}

static bool screensheet_is_shown(const screensheet_shown *shown, core_str_t name) {
    return screensheet_find(shown->names, shown->count, name) < shown->count;
}

static void screensheet_show(screensheet_shown *shown, uint8_t place, core_str_t name, uint8_t is_new) {
    if (shown->count >= SCREENSHEET_NAMES || !screensheet_insert(shown->names, &shown->count, place, name)) {
        shown->over++;
        return;
    }
    for (uint8_t index = (shown->count - 1) & UINT8_MAX; index > place; index--) shown->is_new[index] = shown->is_new[index - 1];
    shown->is_new[place] = is_new;
}

static bool screensheet_layer_has(const screensheet_layer *layer, core_str_t name) {
    const screensheet *sheet = layer->sheet;
    if (screensheet_row_of(layer->blocks, name) == NULL) return false;
    return screensheet_find(sheet->closed, sheet->closed_count, name) >= sheet->closed_count;
}

static void screensheet_lay_order(const screensheet_layer *layer, screensheet_shown *shown) {
    const screensheet *sheet = layer->sheet;
    for (uint8_t index = 0; index < sheet->order_count; index++) {
        core_str_t name = screensheet_name_text(&sheet->order[index]);
        bool added = screensheet_find(sheet->added, sheet->added_count, name) < sheet->added_count;
        bool chosen = layer->is_free || added || screensheet_is_shown(layer->base, name);
        if (chosen && screensheet_layer_has(layer, name)) screensheet_show(shown, shown->count, name, 0);
    }
}

static uint8_t screensheet_behind(const screensheet_shown *base, uint8_t index, const screensheet_shown *shown) {
    for (uint8_t before = index; before > 0; before--) {
        uint8_t place = screensheet_find(shown->names, shown->count, screensheet_name_text(&base->names[before - 1]));
        if (place < shown->count) return (place + 1) & UINT8_MAX;
    }
    return 0;
}

static void screensheet_lay_base(const screensheet_layer *layer, screensheet_shown *shown) {
    for (uint8_t index = 0; index < layer->base->count; index++) {
        core_str_t name = screensheet_name_text(&layer->base->names[index]);
        if (screensheet_is_shown(shown, name) || !screensheet_layer_has(layer, name)) continue;
        screensheet_show(shown, screensheet_behind(layer->base, index, shown), name, layer->sheet->has_order);
    }
}

static void screensheet_lay_added(const screensheet_layer *layer, screensheet_shown *shown) {
    for (uint8_t index = 0; index < layer->sheet->added_count; index++) {
        core_str_t name = screensheet_name_text(&layer->sheet->added[index]);
        if (screensheet_is_shown(shown, name) || !screensheet_layer_has(layer, name)) continue;
        screensheet_show(shown, shown->count, name, 0);
    }
}

static void screensheet_lay_layer(const screensheet_layer *layer, screensheet_shown *shown) {
    if (layer->sheet == NULL) {
        *shown = *layer->base;
        return;
    }
    memset(shown, 0, sizeof *shown);
    screensheet_lay_order(layer, shown);
    screensheet_lay_base(layer, shown);
    screensheet_lay_added(layer, shown);
}

static void screensheet_lay_names(const screenblock_table *blocks, core_str_t names, screensheet_shown *shown) {
    core_str_t rest = names;
    core_str_t name = {NULL, 0};
    core_str_t tail = {NULL, 0};
    while (rest.len > 0) {
        if (!core_str_split_once(rest, core_str_from_cstr(" "), &name, &tail)) {
            name = rest;
            tail.len = 0;
        }
        if (screensheet_row_of(blocks, name) != NULL && !screensheet_is_shown(shown, name)) screensheet_show(shown, shown->count, name, 0);
        rest = tail;
    }
}

static void screensheet_lay_compiled(const screensheet_stand *stand, screensheet_shown *shown) {
    core_str_t line = {NULL, 0};
    core_str_t names = {NULL, 0};
    memset(shown, 0, sizeof *shown);
    if (stand->page->sheet == NULL) return;
    core_str_t rest = core_str_from_cstr(stand->page->sheet);
    while (screenline_next(&rest, &line)) {
        if (screensheet_line_kind(line, &names) == SCREENSHEET_ORDER_LINE) screensheet_lay_names(stand->blocks, names, shown);
    }
}

void screensheet_lay(const screensheet_stand *stand, screensheet_laid *laid) {
    bool is_free = screensheet_free_page(stand->page, NULL);
    screensheet_layer club = {stand->blocks, &laid->shown, stand->club, is_free};
    screensheet_layer own = {stand->blocks, &laid->base, stand->own, screensheet_free_page(stand->page, stand->club)};
    screensheet_lay_compiled(stand, &laid->shown);
    screensheet_lay_layer(&club, &laid->base);
    memset(laid->base.is_new, 0, sizeof laid->base.is_new);
    screensheet_lay_layer(&own, &laid->shown);
}
