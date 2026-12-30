#include "lib/base/core/narrow.h"
#include "lib/view/screenframe/src/screenframe_work.h"

enum { PAGE_WORDS_BYTES = 4096, PAGE_DATA_BYTES = 262144, PAGE_STEP = 4, PAGE_TURNS_MAX = 128 };

static bool page_sound(const screenframe_page *page) {
    if (page->person.len == 0 || page->screen.len == 0 || page->doc->part_count == 0) return false;
    if (!frame_notes_sound(page) || !frame_head_sound(page)) return false;
    return page->source_count == page->doc->source_count && page->source_count <= SCREENDOC_SOURCES_MAX;
}

static void page_line(frame_work *work, const char *message, const char *surface) {
    frame_put(work->out, "{'version':'1.0','~':{'surfaceId':", core_str_from_cstr(message));
    frame_put(work->out, "'~'", core_str_from_cstr(surface));
}

static void page_drop(frame_work *work) {
    if (work->page->shown.len == 0) return;
    frame_put(work->out, "{'version':'1.0','deleteSurface':{'surfaceId':", (core_str_t){0});
    frame_put_string(work->out, work->page->shown);
    frame_put(work->out, "}}\n", (core_str_t){0});
}

static void page_lines(frame_work *work) {
    page_drop(work);
    page_line(work, "createSurface", "page");
    frame_put(work->out, ",'catalogId':'https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json'}}\n", (core_str_t){0});
    page_line(work, "updateDataModel", "page");
    frame_put(work->out, ",'value':", (core_str_t){0});
    frame_data(work);
    frame_put(work->out, "}}\n", (core_str_t){0});
    page_line(work, "updateComponents", "page");
    frame_put(work->out, ",'components':[", (core_str_t){0});
    frame_parts(work);
    frame_put(work->out, "]}}\n", (core_str_t){0});
}

static bool page_fits(frame_work *work) {
    screendoc *doc = work->page->doc;
    screenframe_room room;
    if (core_buf_overflow(work->out) || core_buf_overflow(&work->words)) return false;
    if (!screenframe_room_of(&room, core_buf_str(work->out), work->arena) || !screenframe_room_enough(&room)) return false;
    if (frame_all_denied(work->page)) return true;
    uint64_t own = room.components - doc->part_count;
    return screendoc_drawn(doc, &work->feed) + own <= SCREENDOC_DRAWN_MAX && screendoc_computed(doc, &work->feed) <= SCREENDOC_COMPUTED_MAX &&
           screendoc_spoken(doc, &work->feed) <= SCREENDOC_SPOKEN_MAX;
}

static bool page_is_alerts(const frame_work *work, uint32_t index) {
    const screendoc_read *read = work->page->doc->sources[index].read;
    return read != NULL && core_str_eq(core_str_from_cstr(read->name), work->page->alerts.read);
}

static uint32_t page_longest(const frame_work *work, bool alerts) {
    uint32_t longest = SCREENDOC_SOURCES_MAX;
    for (uint32_t index = 0; index < work->page->source_count; index++) {
        if (work->feed.rows[index] <= 1 || page_is_alerts(work, index) != alerts) continue;
        if (longest == SCREENDOC_SOURCES_MAX || work->feed.rows[index] > work->feed.rows[longest]) longest = index;
    }
    return longest;
}

static bool page_shorten(frame_work *work) {
    uint32_t longest = page_longest(work, false);
    if (longest == SCREENDOC_SOURCES_MAX) longest = page_longest(work, true);
    if (longest == SCREENDOC_SOURCES_MAX) return false;
    uint32_t rows = work->feed.rows[longest];
    uint32_t step = rows < PAGE_STEP ? 1 : rows / PAGE_STEP;
    work->feed.rows[longest] = core_at_most_u8(rows - step, SCREENDOC_ROWS_MAX);
    return true;
}

static bool page_feed(frame_work *work) {
    char *bytes = core_arena_alloc(work->arena, PAGE_DATA_BYTES, 1);
    core_buf_t data;
    core_buf_t *lines = work->out;
    bool room = bytes != NULL;
    do {
        if (!room || !core_buf_init(&data, bytes, PAGE_DATA_BYTES)) return false;
        work->out = &data;
        frame_data(work);
        work->out = lines;
        room = !core_buf_overflow(&data) || page_shorten(work);
    } while (core_buf_overflow(&data));
    if (json_parse(work->arena, core_buf_str(&data), NULL, (json_output_t){&work->data, NULL}) != JSON_OK) return false;
    work->feed.data = work->data;
    return true;
}

uint8_t frame_wanted(const screendoc_source *source, const screenframe_source *rows) {
    int64_t wanted = 0;
    if (!json_get_i64(json_obj_get(source->value, core_str_from_cstr("rows")), &wanted)) wanted = SCREENDOC_ROWS_MAX;
    int64_t count = (int64_t)json_len(rows->rows);
    if (count <= 0 || wanted <= 0) return 0;
    return core_at_most_u8((uint64_t)(count < wanted ? count : wanted), SCREENDOC_ROWS_MAX);
}

static void page_begin(frame_work *work) {
    for (uint32_t index = 0; index < work->page->source_count; index++) {
        const screenframe_source *source = &work->page->sources[index];
        work->feed.rows[index] = frame_state(source) == SCREENFRAME_ROWS ? frame_wanted(&work->page->doc->sources[index], source) : 0;
    }
}

static bool page_fit(frame_work *work, char *bytes) {
    if (!page_feed(work)) return false;
    for (uint32_t turn = 0; turn < PAGE_TURNS_MAX; turn++) {
        work->missing = frame_alerts_missing(work);
        if (!core_buf_init(work->out, bytes, SCREENFRAME_LINES_MAX)) return false;
        page_lines(work);
        if (page_fits(work)) return true;
        if (!page_shorten(work)) return false;
    }
    return false;
}

bool screenframe_page_write(core_buf_t *lines, const screenframe_page *page, core_arena_t *arena) {
    size_t mark = core_arena_mark(arena);
    frame_work *work = core_arena_alloc(arena, sizeof *work, _Alignof(frame_work));
    char *words = core_arena_alloc(arena, PAGE_WORDS_BYTES, 1);
    char *bytes = core_arena_alloc(arena, SCREENFRAME_LINES_MAX, 1);
    core_buf_t out = {0};
    core_buf_truncate(lines, 0);
    if (work == NULL || words == NULL || bytes == NULL || !page_sound(page)) return core_arena_reset_to(arena, mark) && false;
    *work = (frame_work){.page = page, .out = &out, .arena = arena};
    page_begin(work);
    bool good = core_buf_init(&work->words, words, PAGE_WORDS_BYTES) && page_fit(work, bytes);
    if (good) core_buf_put_str(lines, core_buf_str(&out));
    return core_arena_reset_to(arena, mark) && good && !core_buf_overflow(lines);
}
