#include "lib/view/pageblocks/src/pageblocks_internal.h"

enum { READ_NONE = PAGEBLOCKS_SOURCES };

typedef struct read_work {
    const pageblocks_bound *bound;
    const face_source *source;
    uint32_t index;
    uint32_t place;
} read_work;

static read_work read_work_of(const pageblocks *look, uint32_t index) {
    read_work work = {.index = index, .place = index % SCREENBLOCK_SOURCES, .bound = pageblocks_bound_of(look, index / SCREENBLOCK_SOURCES)};
    work.source = &work.bound->part->drawn->sources[work.place];
    return work;
}

static bool read_text(const pageblocks *look, uint32_t index, core_buf_t *out, char *place) {
    return core_buf_init(out, place, PAGEBLOCKS_ASKED_BYTES) && pageblocks_ask_text(look, index, out);
}

static bool read_same(pageblocks *look, uint32_t index) {
    core_buf_t text;
    uint8_t state = SCREENFRAME_FAILED;
    read_work held = read_work_of(look, look->answered);
    read_work own = read_work_of(look, index);
    if (own.source->look != held.source->look || own.source->only != held.source->only) return false;
    if (!core_str_eq(pageblocks_after(look, index), pageblocks_after(look, look->answered))) return false;
    if (!pageblocks_handed(look, index, &state) || state != SCREENFRAME_ROWS) return false;
    return read_text(look, index, &text, look->other) && core_str_eq(core_buf_str(&text), core_str_from_cstr(look->asked));
}

static uint32_t read_next(pageblocks *look, bool *held) {
    uint8_t state = SCREENFRAME_FAILED;
    *held = look->held_state == PAGEBLOCKS_READ;
    for (uint32_t index = 0; *held && index < PAGEBLOCKS_SOURCES; index++) {
        if (look->slots[index].phase == PAGEBLOCKS_WAITING && read_same(look, index)) return index;
    }
    *held = false;
    for (uint32_t index = 0; index < PAGEBLOCKS_SOURCES; index++) {
        if (look->slots[index].phase == PAGEBLOCKS_WAITING && pageblocks_handed(look, index, &state)) return index;
    }
    for (uint32_t step = 1; step <= PAGEBLOCKS_SOURCES; step++) {
        uint32_t index = (look->turn + step) % PAGEBLOCKS_SOURCES;
        if (look->slots[index].phase == PAGEBLOCKS_ASKED) return index;
    }
    return READ_NONE;
}

static uint64_t read_only_row(const pageblocks *look, const rows_data *data) {
    rows_place row = {0};
    char digits[ROWS_DIGITS_BYTES];
    if (look->plan.thing.len == 0) return 0;
    for (uint32_t index = 0; index < ROWS_BOUND_ROWS && rows_data_next(data, &row); index++) {
        if (core_str_eq(rows_data_text(data, row, core_str_from_cstr("id"), digits), look->plan.thing)) return UINT64_C(1) << index;
    }
    return 0;
}

static bool read_only_whole(const rows_data *data) {
    rows_place row = {0};
    uint32_t count = 0;
    while (rows_data_next(data, &row)) count++;
    return count <= ROWS_BOUND_ROWS && rows_data_rest(data, (rows_place){.end = data->bytes}, data->table->shape) == 0;
}

static bool read_open(pageblocks *look, const read_work *work, rows_data *data) {
    rows_place found = {0};
    if (!rows_data_open(data, look->answer, look->held.bytes, work->source->look->thing)) return false;
    if (look->classes_left_out != 0 && rows_data_closed(data, look->classes_left_out)) return false;
    return pageblocks_joined(work->bound) || !work->bound->sources[work->place].pressed || !rows_data_idless(data, &found);
}

static bool read_keep(pageblocks *look, const read_work *work, const rows_data *data, uint64_t kept) {
    if (!pageblocks_joined(work->bound)) return pageblocks_put_rows(look, work->index, data, kept);
    pageblocks_keep_raw(look, work->index, data);
    return true;
}

static void read_take(pageblocks *look, const read_work *work) {
    rows_data data = {0};
    pageblocks_slot *slot = &look->slots[work->index];
    bool later = pageblocks_after(look, work->index).len > 0;
    uint64_t kept = UINT64_MAX;
    if (!read_open(look, work, &data)) return;
    slot->before = later ? look->held.before : 0;
    slot->gone = later && look->held.gone;
    if (work->source->only) kept = read_only_row(look, &data);
    if (kept == 0) {
        slot->state = read_only_whole(&data) ? SCREENFRAME_NONE : SCREENFRAME_FAILED;
    } else if (read_keep(look, work, &data, kept)) {
        pageblocks_hand_on(look, work->index, &data, kept);
    }
}

static bool read_recorded(pageblocks *look, uint32_t index, const pageblocks_source *source) {
    if (source->look->class != FACE_STORED || look->slots[index].phase == PAGEBLOCKS_ASKED) return true;
    return pageblocks_record(look, source);
}

static uint8_t read_batch(const json_value_t *arguments) {
    int64_t limit = 0;
    if (!json_get_i64(json_obj_get(arguments, core_str_from_cstr("limit")), &limit)) return 0;
    return limit > 0 && limit <= SCREENDOC_ROWS_MAX ? limit & UINT8_MAX : 0;
}

static pageblocks_state read_ask(pageblocks *look, const read_work *work) {
    core_buf_t text;
    json_limits_t limits = json_limits_default();
    pageblocks_source source = {.look = work->source->look, .after = pageblocks_after(look, work->index), .rows = ROWS_PAGE_ROWS,
                                 .classes_left_out = look->classes_left_out};
    if (work->source->only) source.only = look->plan.thing;
    look->held = (pageblocks_answer){.place = look->answer, .capacity = sizeof look->answer};
    look->answered = work->index;
    if (!read_text(look, work->index, &text, look->asked)) return PAGEBLOCKS_FAILED;
    if (json_parse(&look->arena, core_buf_str(&text), &limits, (json_output_t){&source.arguments, NULL}) != JSON_OK) return PAGEBLOCKS_FAILED;
    look->slots[work->index].batch = read_batch(source.arguments);
    if (!read_recorded(look, work->index, &source)) return PAGEBLOCKS_FAILED;
    const pageblocks_asks *asks = &look->own.asks;
    pageblocks_state state = asks->ops->read(asks->context, &look->own.ask, &source, &look->held);
    if (!pageblocks_own_change(look) || look->held.bytes > sizeof look->answer) return PAGEBLOCKS_FAILED;
    return state;
}

static void read_deny_block(pageblocks *look, const read_work *work) {
    uint32_t first = work->index - work->place;
    look->slots[work->index].state = SCREENFRAME_DENIED;
    look->slots[work->index].left_out = work->source->extra;
    if (!pageblocks_joined(work->bound) || work->source->extra) return;
    for (uint32_t place = 0; place < work->bound->part->drawn->source_count; place++) {
        look->slots[first + place].state = SCREENFRAME_DENIED;
        look->slots[first + place].phase = PAGEBLOCKS_OVER;
        look->slots[first + place].denied = true;
    }
}

static void read_joined(pageblocks *look, const read_work *work) {
    uint32_t first = work->index - work->place;
    if (!pageblocks_joined(work->bound) || look->slots[first].denied) return;
    for (uint32_t place = 0; place < work->bound->part->drawn->source_count; place++) {
        uint8_t phase = look->slots[first + place].phase;
        if (phase == PAGEBLOCKS_WAITING || phase == PAGEBLOCKS_ASKED) return;
    }
    pageblocks_join(look, first / SCREENBLOCK_SOURCES);
}

static void read_count(pageblocks *look) {
    look->unread = 0;
    for (uint32_t index = 0; index < PAGEBLOCKS_SOURCES; index++) {
        uint8_t phase = look->slots[index].phase;
        if (phase == PAGEBLOCKS_WAITING || phase == PAGEBLOCKS_ASKED) look->unread++;
    }
}

static bool read_late(const pageblocks *look) {
    const pageblocks_asks *asks = &look->own.asks;
    return asks->ops != NULL && asks->ops->late != NULL && asks->ops->late(asks->context);
}

static bool read_again(const pageblocks *look, pageblocks_slot *slot) {
    uint64_t now_ms = look->own.moment.now_ms;
    if (slot->phase == PAGEBLOCKS_WAITING) slot->since_ms = now_ms;
    return now_ms - slot->since_ms < PAGEBLOCKS_SOURCE_MS && !read_late(look);
}

static bool read_any_ready(const pageblocks *look) {
    uint8_t state = SCREENFRAME_FAILED;
    for (uint32_t index = 0; index < PAGEBLOCKS_SOURCES; index++) {
        if (look->slots[index].phase == PAGEBLOCKS_WAITING && pageblocks_handed(look, index, &state)) return true;
    }
    return false;
}

static void read_settle(pageblocks *look, const read_work *work, bool held) {
    pageblocks_slot *slot = &look->slots[work->index];
    size_t mark = core_arena_mark(&look->arena);
    if (!held) look->held_state = read_ask(look, work) & UINT8_MAX;
    bool back = core_arena_reset_to(&look->arena, mark);
    if (look->held_state == PAGEBLOCKS_LATER && read_again(look, slot)) {
        slot->phase = PAGEBLOCKS_ASKED;
        look->waits = !read_any_ready(look);
        return;
    }
    slot->phase = PAGEBLOCKS_OVER;
    slot->words_cut = false;
    slot->words_changed = false;
    if (look->held_state == PAGEBLOCKS_DENIED) read_deny_block(look, work);
    if (look->held_state == PAGEBLOCKS_READ && back) read_take(look, work);
}

static void read_without(pageblocks *look, const read_work *work, uint8_t state) {
    pageblocks_slot *slot = &look->slots[work->index];
    slot->phase = PAGEBLOCKS_OVER;
    slot->state = state;
    slot->words_cut = false;
    slot->words_changed = false;
    if (state == SCREENFRAME_DENIED) read_deny_block(look, work);
}

void pageblocks_read_one(pageblocks *look) {
    bool held = false;
    uint8_t state = SCREENFRAME_FAILED;
    uint32_t index = read_next(look, &held);
    look->waits = false;
    if (index != READ_NONE) {
        read_work work = read_work_of(look, index);
        look->turn = index;
        if (!pageblocks_handed(look, index, &state)) state = SCREENFRAME_FAILED;
        if (state != SCREENFRAME_ROWS) {
            read_without(look, &work, state);
        } else if (!held && read_late(look)) {
            read_without(look, &work, SCREENFRAME_FAILED);
        } else {
            read_settle(look, &work, held);
        }
        read_joined(look, &work);
    }
    read_count(look);
}
