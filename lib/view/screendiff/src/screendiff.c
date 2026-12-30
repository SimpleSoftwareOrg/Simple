#include <string.h>

#include "lib/view/screendiff/src/screendiff_internal.h"

static core_str_t new_blocks(diff_work *work, const json_value_t *blocks) {
    core_buf_t out;
    if (!diff_room(work, &out)) return (core_str_t){0};
    for (size_t index = 0; index < json_len(blocks); index++) {
        const screendiff_name wanted = {.name = diff_text(json_at(blocks, index), "block"), .kind = SCREENDIFF_OF_BLOCK};
        core_buf_put_str(&out, core_str_from_cstr(index > 0 ? ", \"" : "\""));
        core_buf_put_str(&out, diff_title(work, &wanted));
        core_buf_put_char(&out, '"');
    }
    return core_buf_str(&out);
}

static void new_page(diff_work *work, const json_value_t *page) {
    const json_value_t *menu = diff_get(page, "menu");
    const diff_said said = {.now = diff_text(page, "title"), .was = diff_text(page, "address"), .key = new_blocks(work, diff_get(page, "blocks"))};
    work->about = diff_value(work, diff_get(menu, "place"));
    diff_say(work, menu == NULL ? "A new page, \"~n\", at ~w, with ~k." : "A new page, \"~n\", at ~w, in the menu at place ~a, with ~k.", &said);
    diff_say(work, "It is for ~n.", &(diff_said){.now = diff_who(work, page)});
    work->found->weighty = work->found->count;
    work->found->in_menu = menu == NULL ? 0 : 1;
    work->found->menu = menu == NULL ? SCREENDIFF_SAME : SCREENDIFF_ADDED;
}

static bool read_one(core_arena_t *arena, core_str_t text, const json_value_t **root) {
    if (text.len == 0) return true;
    return json_parse(arena, text, NULL, (json_output_t){root, NULL}) == JSON_OK && json_type(*root) == JSON_OBJECT;
}

static bool read_both(diff_work *work, diff_pair *pair) {
    work->rooms = core_arena_alloc(work->arena, sizeof *work->rooms, _Alignof(diff_rooms));
    if (work->rooms == NULL || work->ask->after.len == 0) return false;
    if (!read_one(work->arena, work->ask->before, &pair->before) || !read_one(work->arena, work->ask->after, &pair->after)) return false;
    return diff_told_room(work, pair);
}

bool screendiff_read(const screendiff_ask *ask, core_arena_t *scratch, screendiff *found) {
    diff_work work = {.ask = ask, .found = found, .arena = scratch, .prefix = ""};
    diff_pair pair = {0};
    size_t mark = core_arena_mark(scratch);
    memset(found, 0, sizeof *found);
    found->page = ask->page;
    bool good = read_both(&work, &pair);
    if (good && !ask->page) diff_block(&work, &pair);
    else if (good && pair.before == NULL) new_page(&work, pair.after);
    else if (good) diff_page(&work, &pair);
    return core_arena_reset_to(scratch, mark) && good && !work.full;
}

uint32_t screendiff_shown(const screendiff *found) {
    return found->count < SCREENDIFF_LINES ? found->count : SCREENDIFF_LINES;
}

core_str_t screendiff_words(const screendiff *found, uint32_t index) {
    return (core_str_t){.ptr = found->lines[index].words, .len = found->lines[index].bytes};
}

static void more_weighty(const screendiff *found, uint32_t shown, core_buf_t *out) {
    const char *about = found->page ? " in who sees it, where it leads or what is taken off" : " in what its buttons do, when they are shown or what it reads";
    uint32_t rest = found->count - shown;
    if (found->weighty <= shown) return;
    uint32_t weighty = found->weighty - shown;
    core_buf_put_char(out, ',');
    if (weighty == rest && rest > 1) core_buf_put_str(out, core_str_from_cstr(" all"));
    if (weighty < rest) core_buf_put_char(out, ' ');
    if (weighty < rest) core_buf_put_u64(out, weighty);
    if (weighty < rest) core_buf_put_str(out, core_str_from_cstr(" of them"));
    core_buf_put_str(out, core_str_from_cstr(about));
}

void screendiff_more(const screendiff *found, uint32_t shown, core_buf_t *out) {
    if (found->count <= shown) return;
    core_buf_put_str(out, core_str_from_cstr("And "));
    core_buf_put_u64(out, found->count - shown);
    core_buf_put_str(out, core_str_from_cstr(found->count - shown == 1 ? " more change" : " more changes"));
    more_weighty(found, shown, out);
    core_buf_put_char(out, '.');
}

void screendiff_tell(const screendiff *found, core_buf_t *out) {
    uint32_t shown = screendiff_shown(found);
    if (found->count == 0) core_buf_put_str(out, core_str_from_cstr("\nNothing differs."));
    for (uint32_t index = 0; index < shown; index++) {
        const screendiff_line *line = &found->lines[index];
        core_buf_put_str(out, core_str_from_cstr("\n- "));
        core_buf_put_str(out, screendiff_words(found, index));
        if (line->name_bytes == 0) continue;
        core_buf_put_str(out, core_str_from_cstr(" ("));
        core_buf_put_str(out, (core_str_t){.ptr = line->name, .len = line->name_bytes});
        core_buf_put_char(out, ')');
    }
    if (found->count > shown) core_buf_put_str(out, core_str_from_cstr("\n- "));
    screendiff_more(found, shown, out);
}
