#include "lib/view/blockpage/src/blockpage_internal.h"

enum {
    WEIGH_BLOCK_HEAD = 8,
    WEIGH_BLOCK_STEP = 4,
    WEIGH_MESSAGE_HEAD = 512,
    WEIGH_ENVELOPE = 1024,
    WEIGH_NAME_SIGNS = 4,
    WEIGH_TEN = 10,
    WEIGH_DEPTH = SCREENWEIGHT_DEPTH_MAX + 1,
    WEIGH_ELEMENTS = 32768
};

static const uint64_t weigh_most[BLOCKPAGE_COSTS] = {
    [BLOCKPAGE_COMPONENTS] = SCREENFRAME_ROOM_COMPONENTS,
    [BLOCKPAGE_KEPT] = SCREENFRAME_ROOM_KEPT,
    [BLOCKPAGE_SENT] = SCREENFRAME_ROOM_SENT,
    [BLOCKPAGE_VALUES] = SCREENFRAME_ROOM_VALUES,
    [BLOCKPAGE_BYTES] = SCREENFRAME_ROOM_BYTES,
    [BLOCKPAGE_MESSAGE] = SCREENFRAME_ROOM_MESSAGE - WEIGH_MESSAGE_HEAD,
    [BLOCKPAGE_TEXT] = BLOCKPAGE_TEXT_BYTES - WEIGH_ENVELOPE,
    [BLOCKPAGE_DRAWN] = SCREENFRAME_ROOM_DRAWN,
    [BLOCKPAGE_COMPUTED] = SCREENDOC_COMPUTED_MAX,
    [BLOCKPAGE_SPOKEN] = SCREENDOC_SPOKEN_MAX,
};

static bool weigh_read(blockpage_work *work, const core_buf_t *from, const json_value_t **into) {
    static const json_limits_t limits = {
        .max_depth = WEIGH_DEPTH, .max_input = BLOCKPAGE_BUFFER_BYTES, .max_string = SCREENFRAME_ROOM_TEXT, .max_elements = WEIGH_ELEMENTS};
    if (!blockpage_good(work)) return false;
    json_err_t end = json_parse(work->arena, core_buf_str(from), &limits, (json_output_t){into, NULL});
    work->full = work->full || end == JSON_E_LIMIT;
    return end == JSON_OK;
}

static bool weigh_list(blockpage_work *work, const json_value_t *parts) {
    uint64_t *cost = work->piece.all.cost;
    screenweight weight = {0};
    for (size_t index = 0; index < json_len(parts); index++) {
        if (!frame_text_stands(json_at(parts, index)) || !screenweight_add(&weight, json_at(parts, index))) return false;
    }
    cost[BLOCKPAGE_COMPONENTS] = json_len(parts);
    cost[BLOCKPAGE_KEPT] = weight.kept;
    cost[BLOCKPAGE_SENT] = weight.sent;
    cost[BLOCKPAGE_MESSAGE] += weight.sent;
    cost[BLOCKPAGE_TEXT] += core_buf_len(&work->parts) - 1;
    return true;
}

bool blockpage_weigh_parts(blockpage_work *work) {
    const json_value_t *parts = NULL;
    size_t mark = core_arena_mark(work->arena);
    size_t bytes = core_buf_len(&work->parts);
    if (bytes == 0) return false;
    work->parts_bytes[0] = '[';
    core_buf_put_char(&work->parts, ']');
    bool good = weigh_read(work, &work->parts, &parts) && weigh_list(work, parts);
    work->parts_bytes[0] = ',';
    core_buf_truncate(&work->parts, bytes);
    return core_arena_reset_to(work->arena, mark) && good;
}

static bool weigh_value(blockpage_cost *cost, const json_value_t *value, uint64_t path) {
    screenweight_bulk bulk;
    if (!screenweight_bulk_under(&bulk, value, path) || bulk.longest_key > SCREENFRAME_ROOM_KEY) return false;
    cost->cost[BLOCKPAGE_VALUES] += bulk.values;
    cost->cost[BLOCKPAGE_BYTES] += WEIGH_BLOCK_HEAD * bulk.texts + bulk.bytes;
    cost->cost[BLOCKPAGE_MESSAGE] += bulk.written;
    return true;
}

bool blockpage_weigh_data(blockpage_work *work, uint64_t path) {
    uint64_t *cost = work->piece.all.cost;
    if (!weigh_read(work, &work->data, &work->read)) return false;
    cost[BLOCKPAGE_TEXT] += core_buf_len(&work->data);
    return weigh_value(&work->piece.all, work->read, path);
}

void blockpage_weigh_name(blockpage_work *work) {
    uint64_t *cost = work->piece.all.cost;
    cost[BLOCKPAGE_BYTES] += WEIGH_BLOCK_HEAD + (work->key.len + WEIGH_BLOCK_STEP - 1) / WEIGH_BLOCK_STEP * WEIGH_BLOCK_STEP;
    cost[BLOCKPAGE_TEXT] += work->key.len + WEIGH_NAME_SIGNS;
}

static bool weigh_each(blockpage_work *work, uint32_t source) {
    core_str_t name = work->block->doc->sources[source].name;
    const json_value_t *rows = json_obj_get(json_obj_get(work->read, name), core_str_from_cstr("rows"));
    uint64_t path = work->key.len + name.len + sizeof "//rows/0";
    for (size_t row = BLOCKPAGE_ROWS_LEAST; row < json_len(rows); row++) {
        if (!weigh_value(&work->piece.rows[source], json_at(rows, row), row < WEIGH_TEN ? path : path + 1)) return false;
    }
    return true;
}

static bool weigh_rows(blockpage_work *work, uint32_t source) {
    screendoc *doc = work->block->doc;
    uint8_t shown = work->feed.rows[source];
    uint64_t *cost = work->piece.rows[source].cost;
    if (shown <= BLOCKPAGE_ROWS_LEAST) return true;
    cost[BLOCKPAGE_TEXT] = work->rows_text[source];
    cost[BLOCKPAGE_DRAWN] = screendoc_drawn(doc, &work->feed) + work->rows_charts[source].drawn;
    cost[BLOCKPAGE_COMPUTED] = screendoc_computed(doc, &work->feed);
    cost[BLOCKPAGE_SPOKEN] = screendoc_spoken(doc, &work->feed) + work->rows_charts[source].spoken;
    work->feed.rows[source] = BLOCKPAGE_ROWS_LEAST;
    cost[BLOCKPAGE_DRAWN] -= screendoc_drawn(doc, &work->feed);
    cost[BLOCKPAGE_COMPUTED] -= screendoc_computed(doc, &work->feed);
    cost[BLOCKPAGE_SPOKEN] -= screendoc_spoken(doc, &work->feed);
    work->feed.rows[source] = shown;
    return weigh_each(work, source);
}

bool blockpage_weigh_block(blockpage_work *work) {
    screendoc *doc = work->block->doc;
    uint64_t *cost = work->piece.all.cost;
    if (!blockpage_weigh_parts(work) || !blockpage_weigh_data(work, 1 + work->key.len)) return false;
    blockpage_weigh_name(work);
    cost[BLOCKPAGE_DRAWN] = cost[BLOCKPAGE_COMPONENTS] + work->extra + work->charts.drawn;
    if (work->denied) return true;
    work->feed.data = work->read;
    cost[BLOCKPAGE_DRAWN] += screendoc_drawn(doc, &work->feed) - doc->part_count;
    cost[BLOCKPAGE_COMPUTED] = screendoc_computed(doc, &work->feed);
    cost[BLOCKPAGE_SPOKEN] = screendoc_spoken(doc, &work->feed) + work->charts.spoken;
    for (uint32_t index = 0; index < work->block->source_count; index++) {
        if (!weigh_rows(work, index)) return false;
    }
    return true;
}

static void weigh_add(blockpage_cost *sum, const blockpage_cost *cost) {
    for (uint32_t index = 0; index < BLOCKPAGE_COSTS; index++) sum->cost[index] += cost->cost[index];
}

void blockpage_sum(const blockpage *build, blockpage_cost *sum) {
    *sum = build->own.all;
    for (uint32_t index = 0; index < build->count; index++) weigh_add(sum, &build->pieces[index].all);
}

bool blockpage_within(const blockpage_cost *sum) {
    for (uint32_t index = 0; index < BLOCKPAGE_COSTS; index++) {
        if (sum->cost[index] > weigh_most[index]) return false;
    }
    return true;
}
