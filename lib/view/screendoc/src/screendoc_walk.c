#include "lib/view/screendoc/src/screendoc_internal.h"

enum { WALK_CARDS_MAX = 2, WALK_ROWS_MAX = 1, WALK_PLAIN_WEIGHT = 1, WALK_BESIDE_MOST = 2 };

static size_t walk_least(const screendoc *doc, screendoc_stop *stop, uint32_t index, core_str_t list) {
    if (!core_str_eq(list, core_str_from_cstr("rows"))) return core_str_eq(list, core_str_from_cstr("may")) ? 1 : 0;
    stop->list_source = index;
    return doc->walk.feed->rows[index];
}

static size_t walk_rows(const screendoc *doc, screendoc_stop *stop, core_str_t path) {
    core_str_t name = {.ptr = path.ptr + 1, .len = path.len - 1};
    core_str_t list = {0};
    core_str_halve(name, core_str_from_cstr("/"), &name, &list);
    uint32_t index = 0;
    while (index < doc->source_count && !core_str_eq(doc->sources[index].name, name)) index++;
    bool rows = core_str_eq(list, core_str_from_cstr("rows"));
    if (index == doc->source_count) return 0;
    if (doc->walk.feed == NULL) return core_str_eq(list, core_str_from_cstr("may")) ? 1 : 0;
    if (doc->walk.feed->least) return walk_least(doc, stop, index, list);
    stop->list = json_obj_get(json_obj_get(doc->walk.feed->data, name), list);
    size_t count = json_len(stop->list);
    if (!rows) return count;
    stop->list_source = index;
    return count < doc->walk.feed->rows[index] ? count : doc->walk.feed->rows[index];
}

static void walk_list(const screendoc *doc, screendoc_stop *stop, const json_value_t *children) {
    core_str_t path = screendoc_text(screendoc_get(children, "path"));
    if (path.len == 0) return;
    stop->child = screendoc_part_named(doc, screendoc_text(screendoc_get(children, "componentId")));
    if (path.ptr[0] == '/') {
        stop->end = walk_rows(doc, stop, path);
        return;
    }
    stop->list = json_obj_get(stop->row, path);
    stop->end = json_len(stop->list);
}

static void walk_open(const screendoc *doc, screendoc_stop *stop) {
    const json_value_t *child = screendoc_get(stop->part, "child");
    const json_value_t *children = screendoc_get(stop->part, "children");
    stop->list_source = SCREENDOC_NO_SOURCE;
    if (doc->walk.feed != NULL && doc->walk.feed->least && screendoc_get(stop->part, "juiShown") != NULL) return;
    if (doc->walk.feed != NULL && screendoc_hidden(doc, screendoc_get(stop->part, "juiShown"), stop->row)) return;
    if (child != NULL) {
        stop->child = screendoc_part_named(doc, screendoc_text(child));
        stop->end = 1;
    } else if (json_type(children) == JSON_ARRAY) {
        stop->ids = children;
        stop->end = json_len(children);
    } else {
        walk_list(doc, stop, children);
    }
}

static const json_value_t *walk_beside(screendoc *doc, const screendoc_stop *above, size_t index) {
    doc->walk.looked++;
    uint32_t part = screendoc_part_named(doc, screendoc_text(json_at(above->ids, index)));
    return part < doc->part_count ? doc->parts[part].value : NULL;
}

static uint32_t walk_weight(const json_value_t *part) {
    int64_t weight = 0;
    if (screendoc_is(part, "Icon") && screendoc_get(part, "weight") == NULL) return 0;
    return (json_get_i64(screendoc_get(part, "weight"), &weight) ? weight : WALK_PLAIN_WEIGHT) & UINT8_MAX;
}

static uint32_t walk_weights(screendoc *doc, const screendoc_stop *stop) {
    uint32_t all = 0;
    if (!screendoc_is(stop->part, "Row") || stop->ids == NULL) return 0;
    for (size_t index = 0; index < stop->end; index++) all += walk_weight(walk_beside(doc, stop, index));
    return all;
}

static const screendoc_stop *walk_enter(screendoc *doc, uint32_t part, const screendoc_stop *from) {
    screendoc_walk *walk = &doc->walk;
    if (part >= doc->part_count || walk->depth >= sizeof walk->stops / sizeof *walk->stops) return NULL;
    screendoc_stop *stop = &walk->stops[walk->depth];
    walk->depth++;
    *stop = *from;
    stop->part = doc->parts[part].value;
    walk->looked++;
    walk_open(doc, stop);
    stop->weights = walk_weights(doc, stop);
    return stop;
}

static uint32_t walk_width(screendoc *doc, const screendoc_stop *above, size_t index) {
    if (above->weights == 0) return above->width;
    uint32_t width = above->width * walk_weight(walk_beside(doc, above, index)) / above->weights;
    return width > 0 ? width : 1;
}

static bool walk_row_open(screendoc *doc, const screendoc_stop *above, size_t index) {
    if (above->ids == NULL || above->end > WALK_BESIDE_MOST) return false;
    return above->end == 1 || walk_weight(walk_beside(doc, above, 1 - index)) == 0;
}

static void walk_look(screendoc *doc, const screendoc_stop *above, size_t index, screendoc_stop *stop) {
    bool row = screendoc_is(above->part, "Row");
    bool card = screendoc_is(above->part, "Card");
    bool open = row ? walk_row_open(doc, above, index) : card || screendoc_is(above->part, "Column");
    stop->width = walk_width(doc, above, index);
    stop->cards = above->cards + (card ? 1 : 0);
    stop->rows = above->rows + (row ? 1 : 0);
    stop->hidden = above->hidden || !open || stop->cards > WALK_CARDS_MAX || stop->rows > WALK_ROWS_MAX;
}

static const screendoc_stop *walk_child(screendoc *doc, screendoc_stop *above) {
    size_t index = above->next;
    above->next++;
    screendoc_stop stop = {.row = above->row, .row_index = above->row_index, .source = above->source};
    stop.button = screendoc_is(above->part, "Button");
    walk_look(doc, above, index, &stop);
    if (above->ids != NULL) return walk_enter(doc, screendoc_part_named(doc, screendoc_text(json_at(above->ids, index))), &stop);
    if (screendoc_get(above->part, "child") == NULL) {
        stop.row = json_at(above->list, index);
        stop.row_index = index;
        stop.source = above->list_source;
    }
    return walk_enter(doc, above->child, &stop);
}

void screendoc_walk_begin(screendoc *doc, const screendoc_feed *feed) {
    doc->walk.feed = feed;
    doc->walk.depth = 0;
    doc->walk.looked = 0;
    doc->walk.begun = false;
}

const screendoc_stop *screendoc_walk_next(screendoc *doc) {
    screendoc_walk *walk = &doc->walk;
    screendoc_stop top = {.source = SCREENDOC_NO_SOURCE, .width = SCREENDOC_LINE_LETTERS};
    if (walk->depth == 0) {
        if (walk->begun) return NULL;
        walk->begun = true;
        return walk_enter(doc, screendoc_part_named(doc, core_str_from_cstr("root")), &top);
    }
    while (walk->depth > 0) {
        screendoc_stop *above = &walk->stops[walk->depth - 1];
        const screendoc_stop *entered = above->next < above->end ? walk_child(doc, above) : NULL;
        if (entered != NULL) return entered;
        if (above->next >= above->end) walk->depth--;
    }
    return NULL;
}
