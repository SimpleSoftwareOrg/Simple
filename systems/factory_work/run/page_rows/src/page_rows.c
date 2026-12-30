#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/hex.h"
#include "lib/base/core/narrow.h"
#include "lib/fmt/jutf8/jutf8.h"
#include "systems/factory_work/run/hide/hide.h"
#include "systems/factory_work/run/page_rows/page_rows.h"

enum { PAGE_FIRST_SHOWN = 0x20, PAGE_LAST_SHOWN = 0x7E };

enum { PAGE_NIBBLE_BITS = 4, PAGE_NIBBLE_MASK = 15, PAGE_CODE_MAX = 16, PAGE_CODE_DIGITS = 4, PAGE_LEAD = 0x7F, PAGE_TEN = 10, PAGE_NUMBER_MAX = 12 };

static const char page_ours = PAGE_ROWS_OURS;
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

static void put(page_rows *pen, const char *bytes, size_t len) {
    if (pen->part == pen->ask->part) core_buf_put(pen->into, bytes, len);
    pen->used += core_at_most_u32(len, UINT32_MAX);
    pen->bytes += core_at_most_u32(len, UINT32_MAX);
}

uint32_t page_rows_digits(uint32_t number) {
    uint32_t count = 1;
    while (number >= PAGE_TEN) {
        number /= PAGE_TEN;
        count++;
    }
    return count;
}

static void put_blanks(page_rows *pen, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) put(pen, " ", 1);
}

static void put_number(page_rows *pen, uint32_t number) {
    char room[PAGE_NUMBER_MAX];
    core_buf_t text;
    if (pen->digits == 0u) return;
    CORE_BUF_START(&text, room);
    if (number > 0u) core_buf_put_u64(&text, number);
    put_blanks(pen, 1u + pen->digits - (core_buf_len(&text) & UINT32_MAX));
    put(pen, core_buf_cstr(&text), core_buf_len(&text));
    put_blanks(pen, 1);
}

static void begin_row(page_rows *pen, bool more) {
    if (pen->rows >= pen->ask->rows || pen->bytes + pen->ask->width >= pen->ask->bytes) {
        pen->part++;
        pen->rows = 0;
        pen->bytes = 0;
    }
    pen->used = 0;
    put(pen, &pen->mark, 1);
    put_number(pen, more ? 0u : pen->number);
    pen->start = pen->used;
    if (more) put(pen, PAGE_MORE, sizeof PAGE_MORE - 1u);
    else if (pen->digits == 0u && pen->mark == page_ours) put(pen, " ", 1);
}

static void end_row(page_rows *pen) {
    put(pen, "\n", 1);
    pen->rows++;
    if (pen->part == pen->ask->part) pen->got.rows++;
}

static void put_whole(page_rows *pen, const char *bytes, size_t len) {
    if (pen->used + len > pen->ask->width) {
        end_row(pen);
        begin_row(pen, true);
    }
    put(pen, bytes, len);
}

static void put_code(page_rows *pen, const char *before, uint32_t code, uint32_t least) {
    static const char digits[] = "0123456789ABCDEF";
    char room[PAGE_CODE_MAX];
    core_buf_t text;
    uint32_t count = least;
    while (count < CORE_HEX_SIGNS_OF_BYTE * sizeof code && code >> (PAGE_NIBBLE_BITS * count) != 0u) count++;
    CORE_BUF_START(&text, room);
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

static bool looks_more(const page_rows *pen, const unsigned char *bytes, size_t len) {
    return pen->used == pen->start && len == sizeof PAGE_MORE - 1u && memcmp(bytes, PAGE_MORE, len) == 0;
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

static size_t put_letter(page_rows *pen, core_str_t rest) {
    const unsigned char *bytes = (const unsigned char *)rest.ptr;
    size_t len = json_utf8_seq_len(bytes, rest.len);
    if (len == 0u) {
        put_code(pen, "<0x", bytes[0], CORE_HEX_SIGNS_OF_BYTE);
        return 1;
    }
    if (bytes[0] == '\t') put_whole(pen, PAGE_TAB, sizeof PAGE_TAB - 1u);
    else if (is_unseen(bytes, len) || looks_more(pen, bytes, len) || looks_named(rest)) put_code(pen, "<U+", code_of(bytes, len), PAGE_CODE_DIGITS);
    else put_whole(pen, rest.ptr, len);
    return len;
}

static size_t put_letters(page_rows *pen, core_str_t text, size_t end) {
    size_t place = 0;
    while (place < end) place += put_letter(pen, (core_str_t){text.ptr + place, text.len - place});
    return place;
}

static size_t put_stars(page_rows *pen, size_t count) {
    for (size_t index = 0; index < count; index++) put_whole(pen, "*", 1);
    pen->got.marked++;
    return count;
}

void page_rows_put(page_rows *pen, char mark, core_str_t text) {
    pen->mark = mark;
    begin_row(pen, false);
    for (size_t place = 0; place < text.len;) place += put_letter(pen, (core_str_t){text.ptr + place, text.len - place});
    end_row(pen);
}

void page_rows_quote(page_rows *pen, char mark, core_str_t text) {
    size_t place = 0;
    pen->mark = mark;
    begin_row(pen, false);
    while (place < text.len) {
        bool hide = false;
        size_t step = hide_step(text, place, &hide);
        place += hide ? put_stars(pen, step) : put_letters(pen, (core_str_t){text.ptr + place, text.len - place}, step);
    }
    end_row(pen);
}

void page_rows_mark(page_rows *pen, uint32_t line) {
    if (pen->got.marked < PAGE_ROWS_LINES_MAX) {
        pen->got.lines[pen->got.marked] = line;
        pen->got.places[pen->got.marked] = pen->part;
    }
    pen->got.marked++;
}

static bool is_word_of_one(core_str_t text, core_str_t found) {
    size_t place = 1;
    if (found.ptr[0] != '/' || (found.ptr > text.ptr && found.ptr[-1] == '=')) return false;
    while (place < found.len && found.ptr[place] != '/') place++;
    return place + 1u >= found.len;
}

bool page_rows_telling(core_str_t text) {
    size_t place = 0;
    while (place < text.len) {
        bool found = false;
        size_t step = hide_step(text, place, &found);
        bool excused = found && is_word_of_one(text, (core_str_t){text.ptr + place, step});
        if (found && !excused) return true;
        place += excused ? 1u : step;
    }
    return false;
}

bool page_rows_ask_ok(const page_ask *ask) {
    return ask->width >= PAGE_ROWS_WIDTH_MIN && ask->bytes > ask->width && ask->rows > 0u;
}

page_got page_rows_end(const page_rows *pen) {
    page_got got = pen->got;
    got.parts = pen->part + 1u;
    return got;
}
