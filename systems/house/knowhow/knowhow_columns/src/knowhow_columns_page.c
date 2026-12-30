#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/parse.h"
#include "lib/fmt/jutf8/jutf8.h"
#include "systems/house/knowhow/knowhow_columns/src/knowhow_columns_internal.h"

enum { KNOWHOW_COLUMNS_CONFIRM_ROOM = 128, KNOWHOW_COLUMNS_ASK_ROOM = 288, KNOWHOW_COLUMNS_IDENTITY_ROOM = 24, KNOWHOW_COLUMNS_NUM_ROOM = 16 };

enum {
    KNOWHOW_COLUMNS_DELETE = 0x7F,
    KNOWHOW_COLUMNS_NO_BREAK = 0xA0,
    KNOWHOW_COLUMNS_SOFT_HYPHEN = 0xAD,
    KNOWHOW_COLUMNS_LATIN_LAST = 0xFF,
    KNOWHOW_COLUMNS_CYRILLIC_FIRST = 0x410,
    KNOWHOW_COLUMNS_CYRILLIC_LAST = 0x44F
};

typedef struct knowhow_columns_lines {
    rows *builder;
    uint32_t first;
    uint32_t index;
    uint32_t shown;
    uint32_t bytes;
    uint32_t next;
} knowhow_columns_lines;

typedef struct knowhow_columns_reading {
    uint32_t first;
    uint32_t next;
    uint32_t seen;
    bool is_same;
    bool has_text;
    uint8_t reserved[2];
} knowhow_columns_reading;

static void knowhow_columns_page_line(knowhow_columns_lines *lines, core_str_t line) {
    uint32_t index = lines->index;
    lines->index++;
    if (index < lines->first || lines->next != 0u) return;
    if (lines->shown >= KNOWHOW_COLUMNS_PAGE_LINES || (lines->shown > 0u && lines->bytes + line.len > KNOWHOW_COLUMNS_PAGE_BYTES)) {
        lines->next = index;
        return;
    }
    lines->shown++;
    lines->bytes += line.len & UINT32_MAX;
    if (lines->builder == NULL) return;
    rows_begin(lines->builder, KNOWHOW_COLUMNS_SHAPE_PAGE_LINE);
    rows_text_masked(lines->builder, KNOWHOW_COLUMNS_KEY_WORDS, line, ROWS_MASK_SPACE);
}

static void knowhow_columns_page_pieces(const knowhow_columns_detail *text, knowhow_columns_lines *lines) {
    knowhow_pieces walk;
    knowhow_piece piece;
    core_str_t words;
    knowhow_pieces_open(&walk, text->steps, text->body);
    while (knowhow_pieces_next(&walk, &piece)) {
        if (knowhow_columns_format_piece(text, &piece, &words)) knowhow_columns_page_line(lines, words);
    }
}

static void knowhow_columns_page_walk(const knowhow_columns_page *page, knowhow_columns_lines *lines) {
    knowhow_columns_detail text = {.steps = page->steps, .plain_buf = page->plain, .plain_room = page->plain_room};
    size_t start = 0;
    knowhow_columns_page_pieces(&text, lines);
    text.steps = (core_str_t){0};
    if (page->body.len == 0u) return;
    for (size_t place = 0; place <= page->body.len; place++) {
        if (place < page->body.len && page->body.ptr[place] != '\n') continue;
        text.body = (core_str_t){page->body.ptr + start, place - start};
        if (place > start) knowhow_columns_page_pieces(&text, lines);
        start = place + 1u;
    }
}

static uint32_t knowhow_columns_page_first(const knowhow_columns_page *page, uint32_t *next, bool *has_text) {
    knowhow_columns_lines lines = {.first = page->line};
    knowhow_columns_page_walk(page, &lines);
    if (lines.first >= lines.index) {
        lines = (knowhow_columns_lines){0};
        knowhow_columns_page_walk(page, &lines);
    }
    *next = lines.next;
    *has_text = lines.shown > 0u;
    return lines.first;
}

static void knowhow_columns_page_note(rows *builder, const char *words) {
    rows_begin(builder, KNOWHOW_COLUMNS_SHAPE_PAGE_NOTE);
    rows_text(builder, KNOWHOW_COLUMNS_KEY_WORDS, core_str_from_cstr(words));
}

static void knowhow_columns_page_cells(rows *builder, const knowhow_columns_article *article) {
    rows_begin(builder, KNOWHOW_COLUMNS_SHAPE_PAGE);
    knowhow_columns_put_head(builder, article->article, article->has_text != 0u, article->title);
    if (article->has_text != 0u) knowhow_columns_put_tags(builder, article->tags);
    rows_signed(builder, KNOWHOW_COLUMNS_KEY_CHANGED, article->changed_day);
    rows_unsigned(builder, KNOWHOW_COLUMNS_KEY_VERSION, article->version);
}

static bool knowhow_columns_page_unread(const knowhow_columns_article *article) {
    return article->asked != 0u && article->read == 0u;
}

static bool knowhow_columns_page_letter(const unsigned char *bytes, size_t length) {
    if (length == 1u) return bytes[0] >= ' ' && bytes[0] < KNOWHOW_COLUMNS_DELETE && bytes[0] != '"';
    if (length != UTF8_MULTIBYTE_MIN_LENGTH) return false;
    uint32_t point = json_utf8_character(bytes, length);
    bool latin = point > KNOWHOW_COLUMNS_NO_BREAK && point <= KNOWHOW_COLUMNS_LATIN_LAST && point != KNOWHOW_COLUMNS_SOFT_HYPHEN;
    return latin || (point >= KNOWHOW_COLUMNS_CYRILLIC_FIRST && point <= KNOWHOW_COLUMNS_CYRILLIC_LAST);
}

static bool knowhow_columns_page_trimmed(core_str_t title) {
    return title.ptr != NULL && title.len > 0u && title.ptr[0] != ' ' && title.ptr[title.len - 1u] != ' ';
}

static bool knowhow_columns_page_says_title(const knowhow_columns_article *article) {
    const unsigned char *bytes = (const unsigned char *)article->title.ptr;
    size_t bytes_left = article->title.len;
    if (article->has_text == 0u || !knowhow_columns_page_trimmed(article->title)) return false;
    while (bytes_left > 0u) {
        size_t length = json_utf8_seq_len(bytes, bytes_left);
        if (length == 0u || !knowhow_columns_page_letter(bytes, length)) return false;
        if (bytes[0] == ' ' && bytes[1] == ' ') return false;
        bytes += length;
        bytes_left -= length;
    }
    return true;
}

static void knowhow_columns_page_named(core_buf_t *buffer, const knowhow_columns_article *article) {
    if (knowhow_columns_page_says_title(article)) {
        core_buf_put_str(buffer, core_str_from_cstr("\""));
        core_buf_put_str(buffer, article->title);
        core_buf_put_str(buffer, core_str_from_cstr("\""));
        return;
    }
    core_buf_put_str(buffer, core_str_from_cstr("know-how article "));
    core_buf_put_u64(buffer, article->article);
}

static void knowhow_columns_page_confirm(rows *builder, const knowhow_columns_article *article) {
    char words[KNOWHOW_COLUMNS_ASK_ROOM];
    core_buf_t buffer;
    if (!core_buf_init(&buffer, words, sizeof words)) return;
    core_buf_put_str(&buffer, core_str_from_cstr("Must read. When you have read it, tell Claude: I have read "));
    knowhow_columns_page_named(&buffer, article);
    core_buf_put_str(&buffer, core_str_from_cstr(", version "));
    core_buf_put_u64(&buffer, article->version);
    core_buf_put_str(&buffer, core_str_from_cstr("."));
    rows_begin(builder, KNOWHOW_COLUMNS_SHAPE_PAGE_NOTE);
    rows_text(builder, KNOWHOW_COLUMNS_KEY_WORDS, core_buf_str(&buffer));
}

static void knowhow_columns_page_whom(rows *builder, const knowhow_columns_article *article) {
    char names[KNOWHOW_COLUMNS_CONFIRM_ROOM];
    char words[KNOWHOW_COLUMNS_CONFIRM_ROOM];
    core_buf_t whom;
    core_buf_t buffer;
    if (!core_buf_init(&whom, names, sizeof names) || !core_buf_init(&buffer, words, sizeof words)) return;
    knowhow_columns_name_whom(&whom, article);
    if (core_buf_len(&whom) == 0u) return;
    core_buf_put_str(&buffer, core_str_from_cstr("Required for "));
    core_buf_put_str(&buffer, core_buf_str(&whom));
    rows_begin(builder, KNOWHOW_COLUMNS_SHAPE_PAGE_NOTE);
    rows_text(builder, KNOWHOW_COLUMNS_KEY_WORDS, core_buf_str(&buffer));
}

static void knowhow_columns_page_notes(rows *builder, const knowhow_columns_article *article) {
    if (article->owners_only != 0u) knowhow_columns_page_note(builder, "Owners only");
    knowhow_columns_page_whom(builder, article);
}

static void knowhow_columns_page_way(rows *builder, uint32_t article, const knowhow_columns_reading *reading) {
    if (reading->next != 0u) {
        rows_begin(builder, KNOWHOW_COLUMNS_SHAPE_PAGE_WAY);
        knowhow_columns_put_at(builder, article, reading->next, reading->seen);
        rows_text(builder, KNOWHOW_COLUMNS_KEY_TITLE, core_str_from_cstr("Read on"));
    }
    if (reading->first == 0u) return;
    rows_begin(builder, KNOWHOW_COLUMNS_SHAPE_PAGE_WAY);
    knowhow_columns_put_at(builder, article, 0, 0);
    rows_text(builder, KNOWHOW_COLUMNS_KEY_TITLE, core_str_from_cstr("From the beginning"));
}

static void knowhow_columns_end_add(core_buf_t *buffer, core_str_t text) {
    if (text.len == 0u || text.ptr == NULL) return;
    if (core_buf_len(buffer) == 0u) {
        core_buf_put_str(buffer, text);
        return;
    }
    core_buf_put_str(buffer, core_str_from_cstr(", "));
    core_buf_put_char(buffer, core_ascii_lower(text.ptr[0]));
    core_buf_put_str(buffer, (core_str_t){.ptr = text.ptr + 1, .len = text.len - 1});
}

static void knowhow_columns_page_end(rows *builder, const knowhow_columns_article *article, bool to_read) {
    char words[KNOWHOW_COLUMNS_CONFIRM_ROOM];
    core_buf_t buffer;
    if (!core_buf_init(&buffer, words, sizeof words)) return;
    if (!to_read && knowhow_columns_page_unread(article)) knowhow_columns_end_add(&buffer, core_str_from_cstr("Must read"));
    if (article->owners_only != 0u) knowhow_columns_end_add(&buffer, core_str_from_cstr("Owners only"));
    if (core_buf_len(&buffer) > 0u) rows_text(builder, KNOWHOW_COLUMNS_KEY_END_WORDS, core_buf_str(&buffer));
}

void knowhow_columns_put_page_row(rows *builder, const knowhow_columns_article *article, bool to_read) {
    if (builder == NULL || article == NULL) return;
    knowhow_columns_page_cells(builder, article);
    knowhow_columns_page_end(builder, article, to_read);
    knowhow_columns_put_line_words(builder, article, to_read);
    knowhow_columns_page_notes(builder, article);
    if (!to_read && knowhow_columns_page_unread(article)) knowhow_columns_page_note(builder, "Must read");
}

static void knowhow_columns_page_line_row(rows *builder, uint16_t shape, const char *words) {
    const char *label = shape == KNOWHOW_COLUMNS_SHAPE_PAGE_ASKED_WARN ? "asked_warn" : "asked";
    rows_begin(builder, shape);
    if (shape == KNOWHOW_COLUMNS_SHAPE_PAGE_ASKED || shape == KNOWHOW_COLUMNS_SHAPE_PAGE_ASKED_WARN) {
        rows_text(builder, KNOWHOW_COLUMNS_KEY_ID, core_str_from_cstr(label));
    }
    rows_text(builder, KNOWHOW_COLUMNS_KEY_WORDS, core_str_from_cstr(words));
}

static void knowhow_columns_page_number(rows *builder, uint8_t key, uint32_t value) {
    char digits[KNOWHOW_COLUMNS_NUM_ROOM];
    core_buf_t buffer;
    if (!core_buf_init(&buffer, digits, sizeof digits)) return;
    core_buf_put_u64(&buffer, value);
    rows_text(builder, key, core_buf_str(&buffer));
}

static void knowhow_columns_page_mine(rows *builder, const knowhow_columns_article *article, bool has_read, uint16_t shape) {
    char identity[KNOWHOW_COLUMNS_IDENTITY_ROOM];
    core_buf_t buffer;
    if (!core_buf_init(&buffer, identity, sizeof identity)) return;
    core_buf_put_u64(&buffer, article->article);
    core_buf_put_char(&buffer, '.');
    core_buf_put_u64(&buffer, article->version);
    rows_begin(builder, shape);
    rows_text(builder, KNOWHOW_COLUMNS_KEY_ID, core_buf_str(&buffer));
    rows_text(builder, KNOWHOW_COLUMNS_KEY_WORDS, core_str_from_cstr(has_read ? "Done" : "I have read this"));
    rows_unsigned_data(builder, KNOWHOW_COLUMNS_KEY_WAITS, has_read ? 0u : 1u);
    rows_text(builder, KNOWHOW_COLUMNS_KEY_TAP, core_str_from_cstr("knowhow.read"));
    knowhow_columns_page_number(builder, KNOWHOW_COLUMNS_KEY_THING, article->article);
    knowhow_columns_page_number(builder, KNOWHOW_COLUMNS_KEY_SEEN, article->version);
}

static void knowhow_columns_page_press(rows *builder, const knowhow_columns_page *page) {
    bool has_read = page->has_read != 0u;
    bool asked = page->archived == 0u && page->article->asked != 0u;
    bool warn = asked && !has_read;
    const char *unread = asked ? "You are asked to read this." : "You have not marked this as read.";
    uint16_t asked_shape = warn ? KNOWHOW_COLUMNS_SHAPE_PAGE_ASKED_WARN : KNOWHOW_COLUMNS_SHAPE_PAGE_ASKED;
    uint16_t mine_shape = warn ? KNOWHOW_COLUMNS_SHAPE_PAGE_MINE_WARN : KNOWHOW_COLUMNS_SHAPE_PAGE_MINE;
    knowhow_columns_page_line_row(builder, asked_shape, has_read ? "You have read this version." : unread);
    knowhow_columns_page_mine(builder, page->article, has_read, mine_shape);
}

static bool knowhow_columns_page_presses(const knowhow_columns_page *page) {
    return page->may_press != 0u && page->article->has_text != 0u;
}

static knowhow_columns_reading knowhow_columns_page_reading(const knowhow_columns_page *page) {
    knowhow_columns_reading reading = {0};
    reading.first = knowhow_columns_page_first(page, &reading.next, &reading.has_text);
    reading.seen = reading.first == 0u ? page->article->version : page->begun;
    reading.is_same = reading.seen == page->article->version || page->has_read != 0u;
    return reading;
}

static void knowhow_columns_page_top(rows *builder, const knowhow_columns_page *page, const knowhow_columns_reading *reading) {
    if (page->archived != 0u) knowhow_columns_page_note(builder, "Archived");
    knowhow_columns_page_notes(builder, page->article);
    if (!reading->is_same && reading->seen != 0u) {
        knowhow_columns_page_note(builder, "This article has changed since you began to read it. Read it again from the beginning.");
    }
    if (page->archived != 0u || knowhow_columns_page_presses(page) || !knowhow_columns_page_unread(page->article)) return;
    knowhow_columns_page_confirm(builder, page->article);
}

static void knowhow_columns_page_tail(rows *builder, const knowhow_columns_page *page, const knowhow_columns_reading *reading) {
    static const char again[] = "To mark it as read, start again from the beginning.";
    if (reading->next == 0u && knowhow_columns_page_presses(page)) {
        if (reading->is_same) knowhow_columns_page_press(builder, page);
        if (!reading->is_same) knowhow_columns_page_line_row(builder, KNOWHOW_COLUMNS_SHAPE_PAGE_ASKED, again);
    }
    knowhow_columns_page_way(builder, page->article->article, reading);
}

void knowhow_columns_put_page(rows *builder, const knowhow_columns_page *page) {
    if (builder == NULL || page == NULL || page->article == NULL) return;
    knowhow_columns_reading reading = knowhow_columns_page_reading(page);
    knowhow_columns_lines lines = {.builder = builder, .first = reading.first};
    knowhow_columns_page_cells(builder, page->article);
    knowhow_columns_page_top(builder, page, &reading);
    if (reading.has_text) {
        rows_begin(builder, KNOWHOW_COLUMNS_SHAPE_PAGE_TEXT);
        rows_text(builder, KNOWHOW_COLUMNS_KEY_ID, core_str_from_cstr("text"));
        knowhow_columns_page_walk(page, &lines);
    }
    knowhow_columns_page_tail(builder, page, &reading);
}

void knowhow_columns_put_page_also(rows *builder) {
    if (builder == NULL) return;
    rows_begin(builder, KNOWHOW_COLUMNS_SHAPE_PAGE_ALSO);
    rows_text(builder, KNOWHOW_COLUMNS_KEY_ID, core_str_from_cstr("also"));
    rows_text(builder, KNOWHOW_COLUMNS_KEY_WORDS, core_str_from_cstr("See also"));
}

void knowhow_columns_put_page_link(rows *builder, const knowhow_columns_link_item *link) {
    if (builder == NULL || link == NULL) return;
    rows_begin(builder, KNOWHOW_COLUMNS_SHAPE_PAGE_LINK);
    knowhow_columns_put_head(builder, link->article, link->has_text != 0u, link->title);
}
