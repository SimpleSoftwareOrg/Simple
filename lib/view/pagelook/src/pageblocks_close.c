#include "lib/fmt/jw/jw.h"
#include "lib/view/pagelook/src/pageblocks_internal.h"

static const char *const close_how[] = {[SCREENFRAME_NEW] = "new", [SCREENFRAME_OVER] = "over", [SCREENFRAME_STAY] = "stay"};

static core_str_t close_str(const char *words) {
    return core_str_from_cstr(words);
}

bool pageblocks_page_open(pageblocks *look) {
    blockpage_page page = look->plan.page;
    uint32_t count = page.note_count < BLOCKPAGE_NOTES ? page.note_count : BLOCKPAGE_NOTES;
    if (page.letters == NULL) page.letters = look->asks.rules->letters;
    if (look->signs_lost) {
        for (uint32_t index = 0; index < count; index++) look->notes[index] = page.notes[index];
        look->notes[count] = (blockpage_note){.name = close_str("signs"), .words = close_str("Some signs cannot be shown here.")};
        page.notes = look->notes;
        page.note_count = count + 1;
    }
    return blockpage_open(&look->page, &page);
}

static void close_member(json_writer_t *writer, const char *name, core_str_t value) {
    json_w_key(writer, close_str(name));
    json_w_string(writer, value);
}

static void close_weight(const blockpage *page, json_writer_t *writer) {
    json_w_key(writer, close_str("weight"));
    json_w_begin_array(writer);
    json_w_u64(writer, page->room.components);
    json_w_u64(writer, page->room.values);
    json_w_u64(writer, page->room.bytes);
    json_w_u64(writer, page->room.kept);
    json_w_end_array(writer);
}

static void close_drop(const blockpage *page, json_writer_t *writer) {
    json_w_key(writer, close_str("drop"));
    json_w_begin_array(writer);
    for (uint32_t index = page->below; page->how == SCREENFRAME_NEW && index < page->page.surface_count; index++) {
        json_w_string(writer, page->page.surfaces[index]);
    }
    json_w_end_array(writer);
}

static bool close_first(const pageblocks *look, core_buf_t *lines) {
    json_writer_t writer;
    const blockpage *page = &look->page;
    if (!json_w_init(&writer, lines)) return false;
    json_w_begin_object(&writer);
    close_member(&writer, "at", look->ask.address);
    close_member(&writer, "title", look->plan.page.title);
    close_member(&writer, "how", close_str(close_how[page->how]));
    close_member(&writer, "surface", close_str(page->surface));
    close_member(&writer, "stamp", (core_str_t){.ptr = page->stamp, .len = sizeof page->stamp});
    close_weight(page, &writer);
    close_drop(page, &writer);
    json_w_end_object(&writer);
    core_buf_put_char(lines, '\n');
    return json_w_done(&writer);
}

pageblocks_turn pageblocks_close(pageblocks *look, core_buf_t *lines) {
    core_buf_t drawn;
    core_buf_truncate(lines, 0);
    if (!core_buf_init(&drawn, (char *)look->answer, sizeof look->answer)) return PAGEBLOCKS_BROKEN;
    blockpage_end end = blockpage_close(&look->page, &drawn, &look->arena);
    if (end.verdict == BLOCKPAGE_SHORTER || end.verdict == BLOCKPAGE_FOLD) {
        look->next = end.block;
        return PAGEBLOCKS_MORE;
    }
    if (end.verdict != BLOCKPAGE_FITS || !close_first(look, lines)) return PAGEBLOCKS_BROKEN;
    core_buf_put_str(lines, core_buf_str(&drawn));
    return core_buf_overflow(lines) ? PAGEBLOCKS_BROKEN : PAGEBLOCKS_DONE;
}
