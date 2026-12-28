#include <string.h>

#include "lib/fmt/jw/jw.h"
#include "lib/view/pageblocks/src/pageblocks_internal.h"
#include "lib/view/pagelook/pagelook_clean.h"

enum { ROWS_NONE_BYTES = 2, ROWS_WORD_BITS = 64 };

typedef struct rows_text_kept {
    const rows_data *data;
    rows_bound bound;
    char *place;
    size_t capacity;
    size_t used;
    uint32_t rows;
    bool broken;
    uint8_t reserved[3];
    uint32_t *ends;
} rows_text_kept;

static core_str_t rows_shown_words(void *context, uint8_t kind, core_str_t text) {
    pageblocks *look = context;
    core_buf_t out;
    core_str_t clean = pagelook_clean(look->words, sizeof look->words, text);
    const screenframe_letters *letters = look->own.asks.rules->letters;
    if (kind != ROWS_COLUMN_WORDS || letters == NULL || !core_buf_init(&out, look->plain, sizeof look->plain)) return clean;
    bool lost = screenframe_plain(letters, clean, &out);
    if (core_buf_overflow(&out)) return (core_str_t){0};
    look->signs_lost = look->signs_lost || lost;
    return core_buf_str(&out);
}

static core_str_t rows_whole_words(void *context, uint8_t kind, core_str_t text) {
    pageblocks *look = context;
    (void)kind;
    return pageblocks_whole_clean(look, text, &look->slots[look->writing]);
}

static core_str_t rows_told_words(void *context, uint8_t kind, int64_t value) {
    pageblocks *look = context;
    return face_words_told(&look->told, kind, value);
}

static bool pageblocks_rows_write_bound(pageblocks *look, rows_text_kept *kept, core_buf_t *row) {
    json_writer_t writer;
    rows_words words = {.place = look->masked, .capacity = sizeof look->masked, .shown = rows_shown_words, .shown_whole = rows_whole_words,
                        .context = look, .told = rows_told_words, .led = pageblocks_link_led,
                        .broken = core_str_from_cstr("(not readable)")};
    (void)json_w_init(&writer, row);
    bool written = rows_data_write_bound(kept->data, &kept->bound, &words, &writer);
    kept->broken = kept->broken || (!written && !core_buf_overflow(row));
    return written;
}

static bool rows_one_kept(pageblocks *look, rows_text_kept *kept) {
    core_buf_t row;
    if (!core_buf_init(&row, kept->place + kept->used, kept->capacity - kept->used)) return false;
    if (!pageblocks_rows_write_bound(look, kept, &row)) return false;
    if (kept->rows > 0) kept->place[kept->used] = ',';
    kept->used += core_buf_len(&row) - 1;
    kept->ends[kept->rows] = kept->used & UINT32_MAX;
    kept->rows++;
    return true;
}

static bool rows_all_kept(pageblocks *look, rows_text_kept *kept, uint64_t wanted, uint32_t most) {
    rows_place place = {0};
    bool whole = true;
    for (uint32_t index = 0; whole && index < ROWS_BOUND_ROWS && rows_data_next(kept->data, &place); index++) {
        if ((wanted >> index & 1) == 0) continue;
        uint32_t drawn_saved = look->drawn_used;
        kept->bound.rows = UINT64_C(1) << index;
        whole = kept->rows < most && rows_one_kept(look, kept);
        if (!whole) look->drawn_used = drawn_saved;
    }
    if (kept->rows == 0) kept->place[0] = '[';
    if (kept->rows == 0) kept->used = 1;
    kept->place[kept->used] = ']';
    return whole;
}

static bool rows_values_fit(pageblocks *look, rows_text_kept *kept) {
    json_limits_t limits = json_limits_default();
    const json_value_t *rows = NULL;
    size_t mark = core_arena_mark(&look->arena);
    size_t place = 0;
    limits.max_elements = PAGEBLOCKS_VALUES_MAX;
    json_err_t error = json_parse(&look->arena, (core_str_t){.ptr = kept->place, .len = kept->used + 1}, &limits, &rows, &place);
    if (!core_arena_reset_to(&look->arena, mark) || (error != JSON_OK && error != JSON_E_LIMIT)) kept->broken = true;
    if (error == JSON_OK) return true;
    while (kept->rows > 0 && kept->ends[kept->rows - 1] > place) kept->rows--;
    kept->used = kept->rows > 0 ? kept->ends[kept->rows - 1] : 1;
    kept->place[kept->used] = ']';
    return false;
}

static uint32_t rows_room(const pageblocks *look, uint32_t index) {
    const pageblocks_bound *bound = pageblocks_bound_of(look, index / SCREENBLOCK_SOURCES);
    uint32_t room = look->slot_bytes;
    if (pageblocks_joined(bound)) room *= bound->part->drawn->source_count;
    if (look->slots[index].from + room > PAGEBLOCKS_KEPT_BYTES) room = PAGEBLOCKS_KEPT_BYTES - look->slots[index].from;
    return room < PAGEBLOCKS_TEXT_BYTES ? room : PAGEBLOCKS_TEXT_BYTES;
}

static bool rows_all_there(const rows_data *data, uint64_t wanted) {
    return wanted != UINT64_MAX || rows_data_rest(data, (rows_place){.end = data->bytes}, data->table->shape) == 0;
}

static uint8_t rows_state(const rows_text_kept *kept, bool whole) {
    if (kept->broken) return SCREENFRAME_FAILED;
    if (kept->rows > 0) return SCREENFRAME_ROWS;
    return whole ? SCREENFRAME_NONE : SCREENFRAME_FAILED;
}

static void rows_leave_links(pageblocks *look, const rows_table *table, uint64_t *columns) {
    for (uint32_t index = 0; index < table->column_count && index < ROWS_BOUND_COLUMNS; index++) {
        uint64_t bit = UINT64_C(1) << (index % ROWS_WORD_BITS);
        bool shown = (columns[index / ROWS_WORD_BITS] & bit) != 0 && table->columns[index].kind == ROWS_COLUMN_LINK;
        if (shown && !pageblocks_link_open(look, &table->columns[index])) columns[index / ROWS_WORD_BITS] &= ~bit;
    }
}

static uint32_t rows_not_kept(const rows_data *data, uint64_t wanted, uint32_t kept) {
    rows_place place = {0};
    uint64_t rows = 0;
    if (wanted != UINT64_MAX) return 0;
    while (rows_data_next(data, &place)) rows++;
    uint64_t rest = rows_data_rest(data, (rows_place){.end = data->bytes}, data->table->shape);
    return rest > UINT32_MAX - rows ? 0 : (rows + rest - kept) & UINT32_MAX;
}

static bool pageblocks_rows_kept_run(pageblocks *look, uint32_t index, rows_text_kept *kept, uint64_t wanted) {
    const pageblocks_bound *bound = pageblocks_bound_of(look, index / SCREENBLOCK_SOURCES);
    uint32_t place = index % SCREENBLOCK_SOURCES;
    bool many = bound->part->words[place].many != NULL;
    uint32_t saved = look->writing;
    if (index >= PAGEBLOCKS_SOURCES) return false;
    kept->bound.classes_left_out = look->classes_left_out;
    memcpy(kept->bound.columns, bound->sources[place].columns, sizeof kept->bound.columns);
    rows_leave_links(look, kept->data->table, kept->bound.columns);
    look->writing = index;
    bool whole = rows_all_kept(look, kept, wanted, many ? SCREENDOC_ROWS_MAX : 1);
    look->writing = saved;
    return whole;
}

bool pageblocks_put_rows(pageblocks *look, uint32_t index, const rows_data *data, uint64_t wanted) {
    pageblocks_slot *slot = &look->slots[index];
    const pageblocks_bound *bound = pageblocks_bound_of(look, index / SCREENBLOCK_SOURCES);
    bool many = bound->part->words[index % SCREENBLOCK_SOURCES].many != NULL;
    rows_text_kept kept = {.data = data, .place = (char *)look->kept + slot->from, .capacity = rows_room(look, index), .ends = look->ends};
    slot->state = SCREENFRAME_FAILED;
    slot->words_cut = false;
    slot->words_changed = false;
    if (kept.capacity < ROWS_NONE_BYTES) return false;
    bool whole = pageblocks_rows_kept_run(look, index, &kept, wanted);
    whole = rows_all_there(data, wanted) && whole;
    whole = rows_values_fit(look, &kept) && whole;
    slot->bytes = (kept.used & UINT32_MAX) + 1;
    slot->cut = (slot->cut || !whole) && many;
    slot->rest = slot->cut ? rows_not_kept(data, wanted, kept.rows) : 0;
    slot->state = rows_state(&kept, whole);
    return slot->state != SCREENFRAME_FAILED;
}

void pageblocks_keep_raw(pageblocks *look, uint32_t index, const rows_data *data) {
    pageblocks_slot *slot = &look->slots[index];
    rows_place place = {0};
    rows_place all = {.end = data->bytes};
    uint32_t end = 0;
    uint32_t rows = 0;
    slot->cut = rows_data_rest(data, all, data->table->shape) > 0;
    while (rows_data_next(data, &place) && place.end <= look->slot_bytes) {
        end = place.end;
        rows++;
    }
    slot->cut = slot->cut || place.end > look->slot_bytes;
    slot->state = rows > 0 ? SCREENFRAME_ROWS : SCREENFRAME_NONE;
    if (rows == 0 && slot->cut) slot->state = SCREENFRAME_FAILED;
    if (end > 0) memcpy(look->kept + slot->from, data->tail, end);
    slot->bytes = end;
}

typedef struct join_work {
    screenblock_joining joining;
    const pageblocks_bound *bound;
    uint32_t first;
    bool any;
    bool failed;
    bool cut;
    uint8_t reserved;
} join_work;

static void join_sources(const pageblocks *look, join_work *work) {
    const screenblock_drawn *drawn = work->bound->part->drawn;
    for (uint32_t place = 0; place < drawn->source_count; place++) {
        const pageblocks_slot *slot = &look->slots[work->first + place];
        rows_data *source = &work->joining.sources[place];
        bool read = slot->state == SCREENFRAME_ROWS || slot->state == SCREENFRAME_NONE;
        if (read) read = rows_data_open(source, look->kept + slot->from, slot->bytes, drawn->sources[place].look->thing);
        work->joining.read[place] = read;
        work->joining.cut[place] = slot->cut;
        work->failed = work->failed || !read;
        work->any = work->any || read;
        work->cut = work->cut || slot->cut;
    }
}

static bool join_from(pageblocks *look, join_work *work, rows_data *joined) {
    pageblocks_slot *slot = &look->slots[work->first];
    const screenblock_drawn *drawn = work->bound->part->drawn;
    rows_place first = {0};
    rows_start start = {.after = slot->after};
    slot->before = 0;
    slot->gone = false;
    if (start.after.len == 0) return screenblock_join_run(drawn, &work->joining, joined);
    work->joining.start = &start;
    bool run = screenblock_join_run(drawn, &work->joining, joined);
    work->joining.start = NULL;
    if (!run) return false;
    slot->gone = !start.found || !rows_data_next(joined, &first);
    if (slot->gone) return screenblock_join_run(drawn, &work->joining, joined);
    slot->before = start.before;
    return true;
}

static void join_cut(pageblocks_slot *slot) {
    slot->ends = !slot->cut;
    slot->cut = true;
    slot->rest = 0;
}

static bool join_rows(pageblocks *look, join_work *work) {
    rows_data joined = {0};
    rows_place found = {0};
    pageblocks_slot *slot = &look->slots[work->first];
    if (!work->any || !join_from(look, work, &joined)) return false;
    if (work->bound->sources[0].pressed && rows_data_idless(&joined, &found)) return false;
    slot->cut = false;
    slot->ends = false;
    if (!pageblocks_put_rows(look, work->first, &joined, UINT64_MAX)) return false;
    if (work->cut) join_cut(slot);
    return slot->state == SCREENFRAME_ROWS || (!work->failed && !work->cut);
}

void pageblocks_join(pageblocks *look, uint32_t block) {
    join_work work = {.bound = pageblocks_bound_of(look, block), .first = block * SCREENBLOCK_SOURCES};
    pageblocks_slot *slot = &look->slots[work.first];
    size_t mark = core_arena_mark(&look->arena);
    work.joining.now_utc = look->own.ask.now_utc;
    work.joining.capacity = PAGEBLOCKS_ANSWER_BYTES;
    work.joining.place = core_arena_alloc(&look->arena, PAGEBLOCKS_ANSWER_BYTES, CORE_ARENA_MAX_ALIGN);
    join_sources(look, &work);
    bool good = work.joining.place != NULL && join_rows(look, &work);
    good = core_arena_reset_to(&look->arena, mark) && good;
    if (!good) slot->state = SCREENFRAME_FAILED;
    slot->part_only = good && work.failed;
}
