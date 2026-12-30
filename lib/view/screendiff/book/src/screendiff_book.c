#include "lib/view/screendiff/book/screendiff_book.h"

#include <string.h>

#include "lib/fmt/jdom/jdom.h"

typedef struct diff_titles {
    const screendiff_book_ask *ask;
    core_arena_t *arena;
} diff_titles;

static core_str_t titles_member(const json_value_t *object, const char *key) {
    core_str_t text = {0};
    return json_get_str(json_obj_get(object, core_str_from_cstr(key)), &text) ? text : (core_str_t){0};
}

static core_str_t titles_deed(const screendoc_rules *rules, core_str_t name) {
    for (uint32_t index = 0; index < rules->press_count; index++) {
        const screendoc_press *press = &rules->presses[index];
        if (core_str_eq(name, core_str_from_cstr(press->name))) return core_str_from_cstr(press->word == NULL ? press->says : press->word);
    }
    return (core_str_t){0};
}

static core_str_t titles_text(const screendiff_book_ask *ask, const screendiff_name *wanted) {
    uint8_t kind = wanted->kind == SCREENDIFF_OF_PAGE ? SCREENBOOK_PAGE : SCREENBOOK_BLOCK;
    screenbook_found found;
    core_str_t text = {0};
    if (screenbook_now(ask->book, &(screenbook_name){.kind = kind, .name = wanted->name}, &found)) return found.text;
    return ask->standard(kind, wanted->name, &text) ? text : (core_str_t){0};
}

static core_str_t titles_setting(const json_value_t *block, core_str_t key) {
    const json_value_t *settings = json_obj_get(block, core_str_from_cstr("settings"));
    for (size_t index = 0; index < json_len(settings); index++) {
        const json_value_t *one = json_at(settings, index);
        if (core_str_eq(titles_member(one, "key"), key)) return titles_member(one, "title");
    }
    return (core_str_t){0};
}

static core_str_t titles_read(core_arena_t *arena, core_str_t text, const screendiff_name *wanted) {
    const json_value_t *root = NULL;
    char *kept = core_arena_alloc(arena, SCREENDIFF_LINE_BYTES, 1);
    size_t mark = core_arena_mark(arena);
    core_str_t title = {0};
    if (kept == NULL || json_parse(arena, text, NULL, (json_output_t){&root, NULL}) != JSON_OK) return title;
    title = wanted->kind == SCREENDIFF_OF_SETTING ? titles_setting(root, wanted->key) : titles_member(root, "title");
    if (title.len > SCREENDIFF_LINE_BYTES) title.len = 0;
    if (title.len > 0) memcpy(kept, title.ptr, title.len);
    return core_arena_reset_to(arena, mark) ? (core_str_t){.ptr = kept, .len = title.len} : (core_str_t){0};
}

static core_str_t titles_of(void *context, const screendiff_name *wanted) {
    const diff_titles *titles = context;
    if (wanted->kind == SCREENDIFF_OF_DEED) return titles_deed(titles->ask->rules, wanted->name);
    core_str_t text = titles_text(titles->ask, wanted);
    return text.len == 0 ? text : titles_read(titles->arena, text, wanted);
}

const screendiff *screendiff_book_read(const screendiff_book_ask *ask, core_arena_t *arena) {
    diff_titles titles = {.ask = ask, .arena = arena};
    screendiff *found = core_arena_alloc(arena, sizeof *found, _Alignof(screendiff));
    const screendiff_ask asked = {.before = ask->before, .after = ask->after, .title = titles_of, .context = &titles, .page = ask->kind == SCREENBOOK_PAGE};
    return found != NULL && screendiff_read(&asked, arena, found) ? found : NULL;
}
