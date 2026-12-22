#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/jutf8/jutf8.h"
#include "systems/factory_work/run/patch/patch.h"
#include "systems/factory_work/run/patch_page/patch_page.h"
#include "systems/factory_work/run/hide/hide.h"

enum { PAGE_FIRST_SHOWN = 0x20, PAGE_LAST_SHOWN = 0x7E };

enum { PAGE_NIBBLE_BITS = 4, PAGE_NIBBLE_MASK = 15, PAGE_CODE_MAX = 16, PAGE_CODE_DIGITS = 4, PAGE_LEAD = 0x7F };

enum { PAGE_POINT_MAX = 80 };

static const char PAGE_STRUCTURE = '#';
static const char PAGE_MORE[] = "\xE2\x80\xA6";
static const char PAGE_TAB[] = "<tab>";

typedef struct page_range {
    uint32_t first;
    uint32_t last;
} page_range;

static const page_range page_blanks[] = {
    {0xA0, 0xA0},       {0x34F, 0x34F},     {0x600, 0x605},     {0x61C, 0x61C},     {0x6DD, 0x6DD},     {0x70F, 0x70F},     {0x890, 0x891},
    {0x8E2, 0x8E2},     {0x115F, 0x1160},   {0x1680, 0x1680},   {0x17B4, 0x17B5},   {0x180B, 0x180F},   {0x2000, 0x200A},   {0x202F, 0x202F},
    {0x205F, 0x205F},   {0x2800, 0x2800},   {0x3000, 0x3000},   {0x3164, 0x3164},   {0xE000, 0xF8FF},   {0xFE00, 0xFE0F},   {0xFFA0, 0xFFA0},
    {0xFFF0, 0xFFFF},   {0x110BD, 0x110BD}, {0x110CD, 0x110CD}, {0x13430, 0x1343F}, {0x16FE4, 0x16FE4}, {0x1BCA0, 0x1BCA3}, {0x1D159, 0x1D159},
    {0x1D173, 0x1D17A}, {0xE0000, 0x10FFFF}};

typedef struct page_pen {
    core_buf_t *into;
    const patch_page_ask *ask;
    patch_page got;
    uint32_t part;
    uint32_t rows;
    uint32_t bytes;
    uint32_t used;
    uint32_t old_left;
    uint32_t new_left;
    uint32_t line;
    char mark;
} page_pen;

static void put(page_pen *pen, const char *bytes, size_t len) {
    if (pen->part == pen->ask->part) core_buf_put(pen->into, bytes, len);
    pen->used += len & UINT32_MAX;
    pen->bytes += len & UINT32_MAX;
}

static void begin_row(page_pen *pen, bool more) {
    if (pen->rows >= pen->ask->rows || pen->bytes + pen->ask->width >= pen->ask->bytes) {
        pen->part++;
        pen->rows = 0;
        pen->bytes = 0;
    }
    pen->used = 0;
    put(pen, &pen->mark, 1);
    if (more) put(pen, PAGE_MORE, sizeof PAGE_MORE - 1u);
    else if (pen->mark == PAGE_STRUCTURE) put(pen, " ", 1);
}

static void end_row(page_pen *pen) {
    put(pen, "\n", 1);
    pen->rows++;
    if (pen->part == pen->ask->part) pen->got.rows++;
}

static void put_whole(page_pen *pen, const char *bytes, size_t len) {
    if (pen->used + len > pen->ask->width) {
        end_row(pen);
        begin_row(pen, true);
    }
    put(pen, bytes, len);
}

static void put_code(page_pen *pen, const char *before, uint32_t code, uint32_t least) {
    static const char digits[] = "0123456789ABCDEF";
    char room[PAGE_CODE_MAX];
    core_buf_t text;
    uint32_t count = least;
    while (count < 2u * sizeof code && code >> (PAGE_NIBBLE_BITS * count) != 0u) count++;
    (void)core_buf_init(&text, room, sizeof room);
    core_buf_put_str(&text, core_str_from_cstr(before));
    for (uint32_t left = count; left > 0u; left--) {
        core_buf_put_char(&text, digits[(code >> (PAGE_NIBBLE_BITS * (left - 1u))) & PAGE_NIBBLE_MASK]);
    }
    core_buf_put_char(&text, '>');
    put_whole(pen, core_buf_cstr(&text), core_buf_len(&text));
}

static uint32_t code_of(const unsigned char *bytes, size_t len) {
    uint32_t code = bytes[0];
    if (len > 1u) code = bytes[0] & (PAGE_LEAD >> len);
    for (size_t index = 1; index < len; index++) {
        code = (code << UTF8_CONTINUATION_BITS) | (bytes[index] & UTF8_CONTINUATION_MASK);
    }
    return code;
}

static bool is_blank(uint32_t code) {
    for (size_t index = 0; index < sizeof page_blanks / sizeof page_blanks[0]; index++) {
        if (code >= page_blanks[index].first && code <= page_blanks[index].last) return true;
    }
    return false;
}

static bool looks_more(const page_pen *pen, const unsigned char *bytes, size_t len) {
    return pen->used == 1u && len == sizeof PAGE_MORE - 1u && memcmp(bytes, PAGE_MORE, len) == 0;
}

static bool is_unseen(const unsigned char *bytes, size_t len) {
    if (len == 1u) return bytes[0] < PAGE_FIRST_SHOWN || bytes[0] > PAGE_LAST_SHOWN;
    return json_utf8_hidden(bytes, len) || is_blank(code_of(bytes, len));
}

static bool looks_named(core_str_t rest) {
    if (rest.ptr[0] == ' ') return rest.len == 1u;
    return core_str_starts_with(rest, core_str_from_cstr(PAGE_TAB)) || core_str_starts_with(rest, core_str_from_cstr("<U+")) ||
           core_str_starts_with(rest, core_str_from_cstr("<0x"));
}

static size_t put_letter(page_pen *pen, core_str_t rest) {
    const unsigned char *bytes = (const unsigned char *)rest.ptr;
    size_t len = json_utf8_seq_len(bytes, rest.len);
    if (len == 0u) {
        put_code(pen, "<0x", bytes[0], 2);
        return 1;
    }
    if (bytes[0] == '\t') put_whole(pen, PAGE_TAB, sizeof PAGE_TAB - 1u);
    else if (is_unseen(bytes, len) || looks_more(pen, bytes, len) || looks_named(rest)) put_code(pen, "<U+", code_of(bytes, len), PAGE_CODE_DIGITS);
    else put_whole(pen, rest.ptr, len);
    return len;
}

static void put_row(page_pen *pen, char mark, core_str_t text) {
    size_t place = 0;
    pen->mark = mark;
    begin_row(pen, false);
    while (place < text.len) place += put_letter(pen, (core_str_t){text.ptr + place, text.len - place});
    end_row(pen);
}

static bool is_word_of_one(core_str_t text, core_str_t found) {
    size_t place = 1;
    if (found.ptr[0] != '/' || (found.ptr > text.ptr && found.ptr[-1] == '=')) return false;
    while (place < found.len && found.ptr[place] != '/') place++;
    return place + 1u >= found.len;
}

static bool is_telling(core_str_t text) {
    size_t place = 0;
    while (place < text.len) {
        bool found = false;
        size_t step = hide_step(text, place, &found);
        if (found && !is_word_of_one(text, (core_str_t){text.ptr + place, step})) return true;
        place += step;
    }
    return false;
}

static void point_at(page_pen *pen) {
    char room[PAGE_POINT_MAX];
    core_buf_t text;
    (void)core_buf_init(&text, room, sizeof room);
    core_buf_put_str(&text, core_str_from_cstr("^ line "));
    core_buf_put_u64(&text, pen->line);
    core_buf_put_str(&text, core_str_from_cstr(" looks like a key or a path of this machine"));
    put_row(pen, PAGE_STRUCTURE, core_buf_str(&text));
    if (pen->got.marked < PATCH_PAGE_LINES_MAX) pen->got.lines[pen->got.marked] = pen->line;
    pen->got.marked++;
}

static bool take(uint32_t *first, uint32_t *second) {
    if (first != NULL && *first == 0u) return false;
    if (second != NULL && *second == 0u) return false;
    if (first != NULL) *first -= 1u;
    if (second != NULL) *second -= 1u;
    return true;
}

static bool in_hunk(page_pen *pen, char mark) {
    if (mark == ' ') return take(&pen->old_left, &pen->new_left);
    if (mark == '-') return take(&pen->old_left, NULL);
    return mark == '+' && take(NULL, &pen->new_left);
}

static void put_line(page_pen *pen, core_str_t line) {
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
    if (!body) mark = PAGE_STRUCTURE;
    put_row(pen, mark, text);
    if (is_telling(text)) point_at(pen);
}

patch_page patch_page_write(core_buf_t *into, core_str_t patch, const patch_page_ask *ask) {
    page_pen pen = {.into = into, .ask = ask};
    size_t from = 0;
    if (patch.ptr == NULL || ask->width < PATCH_PAGE_WIDTH_MIN || ask->bytes <= ask->width || ask->rows == 0u) return pen.got;
    while (from < patch.len) {
        const char *end = memchr(patch.ptr + from, '\n', patch.len - from);
        size_t len = end == NULL ? patch.len - from : (size_t)(end - patch.ptr) - from;
        pen.line++;
        put_line(&pen, (core_str_t){patch.ptr + from, len});
        from += len + 1u;
    }
    pen.got.parts = patch.len == 0u ? 0u : pen.part + 1u;
    return pen.got;
}
