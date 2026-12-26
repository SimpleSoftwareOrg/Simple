#include "lib/view/pagediff/src/pagediff_internal.h"

core_str_t pagediff_shown(const pagediff_side *side, uint32_t value) {
    if (value == 0) return (core_str_t){NULL, 0};
    if (side->values[value].kind == JP_STRING || side->values[value].kind == JP_NUMBER) return side->values[value].text;
    if (side->values[value].kind == JP_TRUE) return pagediff_text_of("true");
    if (side->values[value].kind == JP_FALSE) return pagediff_text_of("false");
    return (core_str_t){NULL, 0};
}

static bool fill_is_open(const pagediff_side *side, uint32_t value) {
    return value != 0 && (side->values[value].kind == JP_BEGIN_OBJ || side->values[value].kind == JP_BEGIN_ARR);
}

static bool fill_format(pagediff_fill *fill, uint32_t value) {
    pagediff_side *side = fill->side;
    uint32_t call = pagediff_child(side, value, pagediff_text_of("@call"));
    uint32_t args;
    uint32_t pattern;
    if (call == 0 || side->values[call].kind != JP_STRING || !pagediff_is(side->values[call].text, "formatString")) return false;
    args = pagediff_child(side, value, pagediff_text_of("args"));
    pattern = pagediff_child(side, args, pagediff_text_of("value"));
    if (pattern == 0 || side->values[pattern].kind != JP_STRING) return false;
    pagediff_put_text(fill, side->values[pattern].text);
    return true;
}

static uint32_t fill_bound(pagediff_fill *fill, uint32_t value, uint32_t path) {
    pagediff_side *side = fill->side;
    if (side->values[value].count != 1 || side->values[path].kind != JP_STRING) {
        pagediff_fail(side, PAGEDIFF_NOT_A_PAGE);
        return 0;
    }
    return pagediff_find(side, fill->base, side->values[path].text);
}

static void fill_open(pagediff_fill *fill, uint32_t value, bool is_data) {
    pagediff_side *side = fill->side;
    jpull_kind_t kind = side->values[value].kind;
    if (fill->depth >= PAGEDIFF_FRAMES_MOST) {
        pagediff_fail(side, PAGEDIFF_TOO_MANY);
        return;
    }
    fill->frames[fill->depth] = (pagediff_frame){
        .key = side->values[value].key,
        .next = side->values[value].first,
        .kind = kind,
        .is_data = is_data,
    };
    fill->depth++;
    if (kind == JP_BEGIN_OBJ) {
        json_w_begin_object(&fill->writer);
    } else {
        json_w_begin_array(&fill->writer);
    }
}

static void fill_close(pagediff_fill *fill) {
    pagediff_frame *frame = &fill->frames[--fill->depth];
    if (frame->kind == JP_BEGIN_OBJ) {
        json_w_end_object(&fill->writer);
    } else {
        json_w_end_array(&fill->writer);
    }
}

static bool fill_is_name(const pagediff_fill *fill, const pagediff_frame *frame, uint32_t child) {
    return fill->depth == 2 && !frame->is_data &&
           pagediff_inner(fill->row, fill->key, fill->side->values[child].key) == MOCKUP_PART;
}

static void fill_write(pagediff_fill *fill, uint32_t value, bool is_data) {
    pagediff_side *side = fill->side;
    uint32_t shown = value;
    bool from_data = is_data;
    side->work++;
    if (!is_data) {
        uint32_t path = pagediff_child(side, value, pagediff_text_of("@path"));
        if (fill_format(fill, value)) return;
        if (path != 0) shown = fill_bound(fill, value, path);
        from_data = path != 0;
    }
    side->work += side->values[shown].text.len;
    if (fill_is_open(side, shown)) {
        fill_open(fill, shown, from_data);
    } else {
        json_w_string(&fill->writer, pagediff_shown(side, shown));
    }
}

static void fill_step(pagediff_fill *fill) {
    pagediff_side *side = fill->side;
    pagediff_frame *frame = &fill->frames[fill->depth - 1];
    uint32_t child = frame->next;
    if (child == 0) {
        fill_close(fill);
        return;
    }
    frame->next = side->values[child].next;
    side->work += side->values[child].key.len;
    if (frame->kind == JP_BEGIN_OBJ) json_w_key(&fill->writer, side->values[child].key);
    if (fill_is_name(fill, frame, child)) {
        json_w_string(&fill->writer, (core_str_t){NULL, 0});
    } else {
        fill_write(fill, child, frame->is_data);
    }
}

static core_str_t fill_parts_count(pagediff_fill *fill, uint32_t value) {
    pagediff_side *side = fill->side;
    uint32_t path;
    uint32_t found;
    uint32_t count = 0;
    if (value == 0 || side->values[value].kind != JP_BEGIN_OBJ) return (core_str_t){NULL, 0};
    path = pagediff_child(side, value, pagediff_text_of("path"));
    found = pagediff_find(side, fill->base, side->values[path].text);
    if (found != 0 && fill_is_open(side, found)) count = side->values[found].count;
    json_w_u64(&fill->writer, count);
    if (!json_w_done(&fill->writer)) pagediff_fail(side, PAGEDIFF_TOO_MANY);
    return core_buf_str(&fill->out);
}

static void fill_reset(pagediff_fill *fill, const pagediff_pair *pair, uint32_t index, uint32_t base) {
    fill->side = &pair->room->sides[index];
    fill->base = base;
    fill->row = fill->side->parts[pair->parts[index]].row;
    fill->key = pair->key;
    fill->depth = 0;
    core_buf_init(&fill->out, fill->out_bytes, sizeof fill->out_bytes);
    core_buf_init(&fill->text, fill->text_bytes, sizeof fill->text_bytes);
    json_w_init(&fill->writer, &fill->out);
}

core_str_t pagediff_fill_in(const pagediff_pair *pair, uint32_t index, uint32_t base) {
    pagediff_fill *fill = &pair->room->fills[index];
    pagediff_side *side = &pair->room->sides[index];
    mockup_kind kind;
    fill_reset(fill, pair, index, base);
    kind = pagediff_kind(fill->row, fill->key);
    if (kind == MOCKUP_PART) return (core_str_t){NULL, 0};
    if (kind == MOCKUP_PARTS) return fill_parts_count(fill, pair->values[index]);
    fill_write(fill, pair->values[index], false);
    while (fill->depth > 0 && side->state == PAGEDIFF_READ) {
        if (side->work > PAGEDIFF_WORK_MOST) {
            pagediff_fail(side, PAGEDIFF_TOO_MANY);
            break;
        }
        fill_step(fill);
    }
    if (side->state == PAGEDIFF_READ && !json_w_done(&fill->writer)) pagediff_fail(side, PAGEDIFF_TOO_MANY);
    return core_buf_str(&fill->out);
}

static bool fill_both_read(const pagediff_pair *pair) {
    return pair->room->sides[0].state == PAGEDIFF_READ && pair->room->sides[1].state == PAGEDIFF_READ;
}

static bool fill_matches(const pagediff_pair *pair, uint32_t left_base, uint32_t right_base) {
    core_str_t left_text = pagediff_fill_in(pair, 0, left_base);
    core_str_t right_text = pagediff_fill_in(pair, 1, right_base);
    return !fill_both_read(pair) || core_str_eq(left_text, right_text);
}

static bool fill_matches_bare(const pagediff_pair *pair, const pagediff_cursor *cursors) {
    uint32_t left_base = cursors[0].count == 0 ? pair->room->sides[0].data : 0;
    uint32_t right_base = cursors[1].count == 0 ? pair->room->sides[1].data : 0;
    return fill_matches(pair, left_base, right_base);
}

bool pagediff_same(const pagediff_pair *pair) {
    pagediff_side *agreed = &pair->room->sides[0];
    pagediff_side *finished = &pair->room->sides[1];
    pagediff_cursor cursors[2];
    bool compared = false;
    pagediff_cursor_of(agreed, pair->parts[0], &cursors[0]);
    pagediff_cursor_of(finished, pair->parts[1], &cursors[1]);
    for (;;) {
        bool has_left = pagediff_next_row(agreed, &cursors[0]);
        bool has_right = pagediff_next_row(finished, &cursors[1]);
        if (!fill_both_read(pair)) return true;
        if (!has_left || !has_right) return compared || fill_matches_bare(pair, cursors);
        if (!fill_matches(pair, pagediff_base(agreed, &cursors[0]), pagediff_base(finished, &cursors[1]))) return false;
        compared = true;
    }
}
