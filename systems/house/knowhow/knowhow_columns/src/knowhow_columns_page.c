#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/fmt/jutf8/jutf8.h"
#include "systems/house/knowhow/knowhow_columns/src/knowhow_columns_internal.h"

enum { KNOWHOW_COLUMNS_NUM_ROOM = 16, KNOWHOW_COLUMNS_YEAR_BYTES = 4, KNOWHOW_COLUMNS_PAGE_TAGS_ROOM = 248 };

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
    uint8_t reserved[3];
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
    lines->bytes += core_at_most_u32(line.len, KNOWHOW_COLUMNS_PAGE_BYTES - lines->bytes);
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

static uint32_t knowhow_columns_page_first(const knowhow_columns_page *page, uint32_t *next) {
    knowhow_columns_lines lines = {.first = page->line};
    knowhow_columns_page_walk(page, &lines);
    if (lines.first >= lines.index) {
        lines = (knowhow_columns_lines){0};
        knowhow_columns_page_walk(page, &lines);
    }
    *next = lines.next;
    return lines.first;
}

static core_str_t knowhow_columns_page_trim(core_str_t text) {
    size_t start = 0;
    size_t finish = text.len;
    while (start < finish && text.ptr[start] == ' ') start++;
    while (finish > start && text.ptr[finish - 1u] == ' ') finish--;
    return (core_str_t){.ptr = text.ptr + start, .len = finish - start};
}

static bool knowhow_columns_page_tag(core_buf_t *buffer, core_str_t tag) {
    core_str_t gap = core_str_from_cstr(core_buf_len(buffer) > 0u ? ", " : "");
    if (tag.len == 0u) return true;
    if (tag.len > KNOWHOW_COLUMNS_TAGS_SHOWN || core_buf_len(buffer) + gap.len > KNOWHOW_COLUMNS_TAGS_SHOWN - tag.len) return false;
    core_buf_put_str(buffer, gap);
    core_buf_put_str(buffer, tag);
    return true;
}

static void knowhow_columns_page_tags(rows *builder, core_str_t tags) {
    char storage[KNOWHOW_COLUMNS_PAGE_TAGS_ROOM];
    core_buf_t buffer;
    size_t start = 0;
    bool more = false;
    if (tags.ptr == NULL || tags.len == 0u || !core_buf_init(&buffer, storage, sizeof storage)) return;
    for (size_t place = 0; place <= tags.len && !more; place++) {
        if (place < tags.len && tags.ptr[place] != ',') continue;
        more = !knowhow_columns_page_tag(&buffer, knowhow_columns_page_trim((core_str_t){tags.ptr + start, place - start}));
        start = place + 1u;
    }
    if (core_buf_len(&buffer) > 0u) rows_text_masked(builder, KNOWHOW_COLUMNS_KEY_TAGS, core_buf_str(&buffer), ROWS_MASK_SPACE);
    rows_unsigned_data(builder, KNOWHOW_COLUMNS_FACT_MORE_TAGS, more);
}

static void knowhow_columns_page_title(rows *builder, bool has_text, core_str_t title) {
    if (has_text && title.len > 0u) rows_text_masked(builder, KNOWHOW_COLUMNS_KEY_TITLE, title, ROWS_MASK_SPACE);
}

static void knowhow_columns_page_cells(rows *builder, const knowhow_columns_article *article) {
    knowhow_columns_page_title(builder, article->has_text != 0u, article->title);
    if (article->has_text != 0u) knowhow_columns_page_tags(builder, article->tags);
    rows_signed(builder, KNOWHOW_COLUMNS_KEY_CHANGED, article->changed_day);
    rows_unsigned(builder, KNOWHOW_COLUMNS_KEY_VERSION, article->version);
    rows_unsigned_data(builder, KNOWHOW_COLUMNS_FACT_OWNERS_ONLY, article->owners_only != 0u);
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

static bool knowhow_columns_page_other_year(const knowhow_columns_article *article) {
    char changed[KNOWHOW_COLUMNS_NUM_ROOM];
    char today[KNOWHOW_COLUMNS_NUM_ROOM];
    if (article->changed_day <= 0 || article->today_day <= 0) return false;
    if (eutime_day_to_text(article->changed_day, changed, sizeof changed) != EUTIME_DAY_TEXT_BYTES) return false;
    if (eutime_day_to_text(article->today_day, today, sizeof today) != EUTIME_DAY_TEXT_BYTES) return false;
    return memcmp(changed, today, KNOWHOW_COLUMNS_YEAR_BYTES) != 0;
}

void knowhow_columns_put_page_row(rows *builder, const knowhow_columns_article *article) {
    if (builder == NULL || article == NULL) return;
    rows_begin(builder, KNOWHOW_COLUMNS_SHAPE_PAGE);
    knowhow_columns_put_id_value(builder, article->article);
    knowhow_columns_put_way(builder, KNOWHOW_COLUMNS_KEY_OPEN, &(knowhow_columns_way){.article = article->article});
    knowhow_columns_page_cells(builder, article);
    rows_unsigned_data(builder, KNOWHOW_COLUMNS_FACT_TO_READ, knowhow_columns_page_unread(article));
    rows_unsigned_data(builder, KNOWHOW_COLUMNS_FACT_OTHER_YEAR, knowhow_columns_page_other_year(article));
    rows_unsigned(builder, KNOWHOW_COLUMNS_FACT_TO_READ_COUNT, article->to_read_count);
}

static void knowhow_columns_page_marks(rows *builder, const knowhow_columns_page *page) {
    const knowhow_columns_article *article = page->article;
    rows_unsigned(builder, KNOWHOW_COLUMNS_FACT_ARTICLE_NUMBER, article->article);
    if (knowhow_columns_page_says_title(article)) rows_text(builder, KNOWHOW_COLUMNS_FACT_SAY_TITLE, article->title);
    rows_unsigned_data(builder, KNOWHOW_COLUMNS_FACT_ARCHIVED, page->archived != 0u);
    rows_unsigned_data(builder, KNOWHOW_COLUMNS_FACT_ASKED, article->asked != 0u);
    rows_unsigned_data(builder, KNOWHOW_COLUMNS_FACT_HAS_READ, page->has_read != 0u);
    rows_unsigned_data(builder, KNOWHOW_COLUMNS_FACT_FOR_EVERYONE, article->everyone != 0u);
    rows_unsigned_data(builder, KNOWHOW_COLUMNS_FACT_FOR_YOU, article->you != 0u);
    rows_unsigned_data(builder, KNOWHOW_COLUMNS_FACT_FOR_BAR, article->bar != 0u);
    rows_unsigned_data(builder, KNOWHOW_COLUMNS_FACT_FOR_DOOR, article->door != 0u);
    rows_unsigned_data(builder, KNOWHOW_COLUMNS_FACT_FOR_POSITIONS, article->positions != 0u);
}

static void knowhow_columns_page_number(rows *builder, uint8_t key, uint32_t value) {
    char digits[KNOWHOW_COLUMNS_NUM_ROOM];
    core_buf_t buffer;
    if (!core_buf_init(&buffer, digits, sizeof digits)) return;
    core_buf_put_u64(&buffer, value);
    rows_text(builder, key, core_buf_str(&buffer));
}

static void knowhow_columns_page_press(rows *builder, const knowhow_columns_page *page) {
    rows_unsigned_data(builder, KNOWHOW_COLUMNS_FACT_TO_CONFIRM, page->has_read == 0u);
    rows_text(builder, KNOWHOW_COLUMNS_KEY_TAP, core_str_from_cstr("knowhow.read"));
    knowhow_columns_page_number(builder, KNOWHOW_COLUMNS_KEY_THING, page->article->article);
    knowhow_columns_page_number(builder, KNOWHOW_COLUMNS_KEY_SEEN, page->article->version);
}

static knowhow_columns_reading knowhow_columns_page_reading(const knowhow_columns_page *page) {
    knowhow_columns_reading reading = {0};
    reading.first = knowhow_columns_page_first(page, &reading.next);
    reading.seen = reading.first == 0u ? page->article->version : page->begun;
    reading.is_same = reading.seen == page->article->version || page->has_read != 0u;
    return reading;
}

static const char *knowhow_columns_page_confirm(const knowhow_columns_page *page, const knowhow_columns_reading *reading) {
    if (page->may_press == 0u || page->article->has_text == 0u) {
        return page->archived == 0u && knowhow_columns_page_unread(page->article) ? "tell" : "none";
    }
    if (reading->next != 0u) return "none";
    if (!reading->is_same) return "again";
    if (page->has_read != 0u) return "read";
    return page->archived == 0u && page->article->asked != 0u ? "asked" : "open";
}

static void knowhow_columns_page_confirms(rows *builder, const knowhow_columns_page *page, const knowhow_columns_reading *reading) {
    const char *confirm = knowhow_columns_page_confirm(page, reading);
    rows_unsigned_data(builder, KNOWHOW_COLUMNS_FACT_CHANGED_SINCE, !reading->is_same && reading->seen != 0u);
    rows_text(builder, KNOWHOW_COLUMNS_FACT_CONFIRM, core_str_from_cstr(confirm));
    if (page->may_press != 0u && page->article->has_text != 0u && reading->next == 0u && reading->is_same) knowhow_columns_page_press(builder, page);
}

static void knowhow_columns_page_ways(rows *builder, uint32_t article, const knowhow_columns_reading *reading) {
    knowhow_columns_way next = {.article = article, .line = reading->next, .begun = reading->seen};
    if (reading->next != 0u) knowhow_columns_put_way(builder, KNOWHOW_COLUMNS_FACT_TO_NEXT, &next);
    if (reading->first != 0u) knowhow_columns_put_way(builder, KNOWHOW_COLUMNS_FACT_TO_START, &(knowhow_columns_way){.article = article});
}

void knowhow_columns_put_page(rows *builder, const knowhow_columns_page *page) {
    if (builder == NULL || page == NULL || page->article == NULL) return;
    knowhow_columns_reading reading = knowhow_columns_page_reading(page);
    knowhow_columns_lines lines = {.builder = builder, .first = reading.first};
    rows_begin(builder, KNOWHOW_COLUMNS_SHAPE_PAGE_ARTICLE);
    knowhow_columns_put_id_value(builder, page->article->article);
    knowhow_columns_page_cells(builder, page->article);
    knowhow_columns_page_marks(builder, page);
    knowhow_columns_page_confirms(builder, page, &reading);
    knowhow_columns_page_ways(builder, page->article->article, &reading);
    knowhow_columns_page_walk(page, &lines);
}

void knowhow_columns_put_page_link(rows *builder, const knowhow_columns_link_item *link) {
    if (builder == NULL || link == NULL) return;
    rows_begin(builder, KNOWHOW_COLUMNS_SHAPE_PAGE_LINK);
    knowhow_columns_put_id_value(builder, link->article);
    knowhow_columns_put_way(builder, KNOWHOW_COLUMNS_KEY_OPEN, &(knowhow_columns_way){.article = link->article});
    knowhow_columns_page_title(builder, link->has_text != 0u, link->title);
}
