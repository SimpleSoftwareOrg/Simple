#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_work/run/patch/patch.h"
#include "systems/factory_work/run/patch_page/patch_page.h"

enum { PAGE_POINT_MAX = 80 };

typedef struct patch_pen {
    page_rows rows;
    uint32_t old_left;
    uint32_t new_left;
    uint32_t line;
} patch_pen;

static void point_at(patch_pen *pen) {
    char room[PAGE_POINT_MAX];
    core_buf_t text;
    (void)core_buf_init(&text, room, sizeof room);
    core_buf_put_str(&text, core_str_from_cstr("^ line "));
    core_buf_put_u64(&text, pen->line);
    core_buf_put_str(&text, core_str_from_cstr(" looks like a key or a path of this machine"));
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
    page_rows_put(&pen->rows, mark, text);
    if (page_rows_telling(text)) point_at(pen);
}

patch_page patch_page_write(core_buf_t *into, core_str_t patch, const patch_page_ask *ask) {
    patch_pen pen = {.rows = {.into = into, .ask = ask}};
    size_t from = 0;
    if (patch.ptr == NULL || patch.len == 0u || !page_rows_ask_ok(ask)) return pen.rows.got;
    while (from < patch.len) {
        const char *end = memchr(patch.ptr + from, '\n', patch.len - from);
        size_t len = end == NULL ? patch.len - from : (size_t)(end - patch.ptr) - from;
        pen.line++;
        put_line(&pen, (core_str_t){patch.ptr + from, len});
        from += len + 1u;
    }
    return page_rows_end(&pen.rows);
}
