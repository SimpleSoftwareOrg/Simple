#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_work/run/patch/patch.h"
#include "systems/factory_work/run/patch_page/patch_page.h"

enum { PAGE_POINT_MAX = 80, PAGE_PLACE_MAX = 40, PAGE_GUTTER = 3, PAGE_SHARE = 2 };

enum { PAGE_LIST_ROWS = 7, PAGE_LIST_LEAST = 52, PAGE_LIST_MOST = 72 };

typedef struct patch_pen {
    page_rows rows;
    uint32_t old_left;
    uint32_t new_left;
    uint32_t line;
} patch_pen;

typedef struct patch_list {
    core_buf_t text;
    page_rows rows;
    uint32_t most;
} patch_list;

static void point_at(patch_pen *pen) {
    char room[PAGE_POINT_MAX];
    core_buf_t text;
    (void)core_buf_init(&text, room, sizeof room);
    core_buf_put_str(&text, core_str_from_cstr("^ line "));
    core_buf_put_u64(&text, pen->line);
    core_buf_put_str(&text, core_str_from_cstr(" looks like a key or a path of this machine"));
    pen->rows.number = 0;
    page_rows_put(&pen->rows, PAGE_ROWS_OURS, core_buf_str(&text));
    page_rows_mark(&pen->rows, pen->line);
}

static bool take(uint32_t *first, uint32_t *second) {
    if (first != NULL && *first == 0u) return false;
    if (second != NULL && *second == 0u) return false;
    if (first != NULL) *first -= 1u;
    if (second != NULL) *second -= 1u;
    return true;
}

static bool in_hunk(patch_pen *pen, char mark) {
    if (mark == ' ') return take(&pen->old_left, &pen->new_left);
    if (mark == '-') return take(&pen->old_left, NULL);
    return mark == '+' && take(NULL, &pen->new_left);
}

static void put_line(patch_pen *pen, core_str_t line) {
    char mark = ' ';
    core_str_t text = line;
    bool body;
    if (line.len > 0u) mark = line.ptr[0];
    body = in_hunk(pen, mark);
    if (body && line.len > 0u) text = (core_str_t){line.ptr + 1, line.len - 1u};
    if (!body && mark != '\\' && !patch_hunk(line.ptr, line.len, &pen->old_left, &pen->new_left)) {
        pen->old_left = 0;
        pen->new_left = 0;
    }
    if (!body) mark = PAGE_ROWS_OURS;
    pen->rows.number = pen->line;
    page_rows_put(&pen->rows, mark, text);
    if (page_rows_telling(text)) point_at(pen);
}

static uint32_t lines_of(core_str_t patch) {
    uint32_t count = 1;
    for (size_t place = 0; place + 1u < patch.len; place++) {
        if (patch.ptr[place] == '\n') count++;
    }
    return count;
}

static patch_page put_part(core_buf_t *into, core_str_t patch, const patch_page_ask *ask, uint32_t digits) {
    patch_pen pen = {.rows = {.into = into, .ask = ask, .digits = digits}};
    size_t from = 0;
    while (from < patch.len) {
        const char *end = memchr(patch.ptr + from, '\n', patch.len - from);
        size_t len = end == NULL ? patch.len - from : (size_t)(end - patch.ptr) - from;
        pen.line++;
        put_line(&pen, (core_str_t){patch.ptr + from, len});
        from += len + 1u;
    }
    return page_rows_end(&pen.rows);
}

static uint32_t list_width(uint32_t width) {
    return width < PAGE_LIST_MOST ? width : PAGE_LIST_MOST;
}

static bool keep_room(patch_page_ask *ask) {
    uint32_t bytes = PAGE_LIST_ROWS * (list_width(ask->width) + 1u);
    if (ask->width < PAGE_LIST_LEAST || PAGE_LIST_ROWS > ask->rows / PAGE_SHARE || bytes > ask->bytes / PAGE_SHARE) return false;
    ask->rows -= PAGE_LIST_ROWS;
    ask->bytes -= bytes;
    return true;
}

static void end_places(patch_list *list) {
    page_rows_put(&list->rows, PAGE_ROWS_OURS, core_buf_str(&list->text));
    core_buf_truncate(&list->text, 0);
}

static void put_words(patch_list *list, core_str_t words) {
    if (core_buf_len(&list->text) + words.len >= list->most) end_places(list);
    if (core_buf_len(&list->text) > 0u) core_buf_put_char(&list->text, ' ');
    core_buf_put_str(&list->text, words);
}

static void put_place(patch_list *list, const patch_page *page, uint32_t index) {
    char room[PAGE_PLACE_MAX];
    core_buf_t words;
    (void)core_buf_init(&words, room, sizeof room);
    core_buf_put_u64(&words, page->lines[index]);
    core_buf_put_str(&words, core_str_from_cstr(" in part "));
    core_buf_put_u64(&words, (uint64_t)page->places[index] + 1u);
    if (index + 1u < page->marked) core_buf_put_char(&words, ',');
    put_words(list, core_buf_str(&words));
}

static uint32_t put_places(core_buf_t *into, const patch_page *page, uint32_t width, uint32_t digits) {
    const patch_page_ask whole = {.width = width, .bytes = UINT32_MAX, .rows = UINT32_MAX};
    char room[PAGE_LIST_MOST];
    patch_list list = {.rows = {.into = into, .ask = &whole, .digits = digits}, .most = width - digits - PAGE_GUTTER};
    (void)core_buf_init(&list.text, room, sizeof room);
    core_buf_put_str(&list.text, core_str_from_cstr("Lines to look at:"));
    for (uint32_t index = 0; index < page->marked && index < PATCH_PAGE_LINES_MAX; index++) put_place(&list, page, index);
    if (page->marked > PATCH_PAGE_LINES_MAX) put_words(&list, core_str_from_cstr("and more"));
    end_places(&list);
    return list.rows.got.rows;
}

patch_page patch_page_write(core_buf_t *into, core_str_t patch, const patch_page_ask *ask) {
    patch_page_ask part;
    patch_page page = {.parts = 0};
    uint32_t digits;
    uint32_t above = 0;
    if (patch.ptr == NULL || patch.len == 0u || !page_rows_ask_ok(ask)) return page;
    part = *ask;
    digits = page_rows_digits(lines_of(patch));
    if (keep_room(&part)) {
        const patch_page_ask none = {.part = UINT32_MAX, .width = part.width, .bytes = part.bytes, .rows = part.rows};
        page = put_part(into, patch, &none, digits);
        if (page.marked > 0u && page.parts > 1u && ask->part < page.parts) above = put_places(into, &page, list_width(ask->width), digits);
    }
    page = put_part(into, patch, &part, digits);
    page.rows += above;
    return page;
}
