#include <stdbool.h>
#include <stdint.h>

#include "systems/house/knowhow/knowhow_columns/src/knowhow_columns_internal.h"

static const rows_field knowhow_columns_page_fields[] = {
    {.name = "id", .shape = KNOWHOW_COLUMNS_SHAPE_PAGE, .key = KNOWHOW_COLUMNS_KEY_ID, .kind = ROWS_COLUMN_IDENTITY,
     .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Number"},
    {.name = "open", .shape = KNOWHOW_COLUMNS_SHAPE_PAGE, .key = KNOWHOW_COLUMNS_KEY_OPEN, .kind = ROWS_COLUMN_LINK,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Open", .thing = "article"},
    {.name = "title", .shape = KNOWHOW_COLUMNS_SHAPE_PAGE, .key = KNOWHOW_COLUMNS_KEY_TITLE, .kind = ROWS_COLUMN_WORDS,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Article"},
    {.name = "tags", .shape = KNOWHOW_COLUMNS_SHAPE_PAGE, .key = KNOWHOW_COLUMNS_KEY_TAGS, .kind = ROWS_COLUMN_WORDS,
     .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_OPEN, .label = "Tags"},
    {.name = "changed", .shape = KNOWHOW_COLUMNS_SHAPE_PAGE, .key = KNOWHOW_COLUMNS_KEY_CHANGED, .kind = ROWS_COLUMN_DAY,
     .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_OPEN, .label = "Changed"},
    {.name = "version", .shape = KNOWHOW_COLUMNS_SHAPE_PAGE, .key = KNOWHOW_COLUMNS_KEY_VERSION, .kind = ROWS_COLUMN_NUMBER,
     .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Version"},
    {.name = "words", .shape = KNOWHOW_COLUMNS_SHAPE_PAGE_NOTE, .key = KNOWHOW_COLUMNS_KEY_WORDS, .kind = ROWS_COLUMN_WORDS,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Note"},
    {.name = "words", .shape = KNOWHOW_COLUMNS_SHAPE_PAGE_LINE, .key = KNOWHOW_COLUMNS_KEY_WORDS, .kind = ROWS_COLUMN_WORDS,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Text"},
    {.name = "open", .shape = KNOWHOW_COLUMNS_SHAPE_PAGE_LINK, .key = KNOWHOW_COLUMNS_KEY_OPEN, .kind = ROWS_COLUMN_LINK,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Open", .thing = "article"},
    {.name = "id", .shape = KNOWHOW_COLUMNS_SHAPE_PAGE_LINK, .key = KNOWHOW_COLUMNS_KEY_ID, .kind = ROWS_COLUMN_IDENTITY,
     .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Number"},
    {.name = "title", .shape = KNOWHOW_COLUMNS_SHAPE_PAGE_LINK, .key = KNOWHOW_COLUMNS_KEY_TITLE, .kind = ROWS_COLUMN_WORDS,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "See also"},
    {.name = "open", .shape = KNOWHOW_COLUMNS_SHAPE_PAGE_WAY, .key = KNOWHOW_COLUMNS_KEY_OPEN, .kind = ROWS_COLUMN_LINK,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Open", .thing = "article"},
    {.name = "id", .shape = KNOWHOW_COLUMNS_SHAPE_PAGE_WAY, .key = KNOWHOW_COLUMNS_KEY_ID, .kind = ROWS_COLUMN_IDENTITY,
     .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Place"},
    {.name = "title", .shape = KNOWHOW_COLUMNS_SHAPE_PAGE_WAY, .key = KNOWHOW_COLUMNS_KEY_TITLE, .kind = ROWS_COLUMN_WORDS,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Where to"},
};

static const rows_list knowhow_columns_page_lists[] = {
    {.name = "notes", .shape = KNOWHOW_COLUMNS_SHAPE_PAGE_NOTE, .parent = KNOWHOW_COLUMNS_SHAPE_PAGE},
    {.name = "text", .shape = KNOWHOW_COLUMNS_SHAPE_PAGE_LINE, .parent = KNOWHOW_COLUMNS_SHAPE_PAGE},
    {.name = "links", .shape = KNOWHOW_COLUMNS_SHAPE_PAGE_LINK, .parent = KNOWHOW_COLUMNS_SHAPE_PAGE},
    {.name = "ways", .shape = KNOWHOW_COLUMNS_SHAPE_PAGE_WAY, .parent = KNOWHOW_COLUMNS_SHAPE_PAGE},
};

const rows_table knowhow_columns_page_table = {
    .columns = knowhow_columns_page_fields,
    .lists = knowhow_columns_page_lists,
    .shape = KNOWHOW_COLUMNS_SHAPE_PAGE,
    .column_count = sizeof knowhow_columns_page_fields / sizeof knowhow_columns_page_fields[0],
    .list_count = sizeof knowhow_columns_page_lists / sizeof knowhow_columns_page_lists[0]};

enum { KNOWHOW_COLUMNS_CONFIRM_ROOM = 128 };

typedef struct knowhow_columns_lines {
    rows *builder;
    uint32_t first;
    uint32_t index;
    uint32_t shown;
    uint32_t bytes;
    uint32_t next;
} knowhow_columns_lines;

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

static void knowhow_columns_page_confirm(rows *builder, const knowhow_columns_article *article) {
    char words[KNOWHOW_COLUMNS_CONFIRM_ROOM];
    core_buf_t buffer;
    if (!core_buf_init(&buffer, words, sizeof words)) return;
    core_buf_put_str(&buffer, core_str_from_cstr("Must read. When you have read it, tell Claude: I have read know-how article "));
    core_buf_put_u64(&buffer, article->article);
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

static void knowhow_columns_page_way(rows *builder, uint32_t article, uint32_t line, const char *words) {
    rows_begin(builder, KNOWHOW_COLUMNS_SHAPE_PAGE_WAY);
    knowhow_columns_put_at(builder, article, line);
    rows_text(builder, KNOWHOW_COLUMNS_KEY_TITLE, core_str_from_cstr(words));
}

void knowhow_columns_put_page_row(rows *builder, const knowhow_columns_article *article) {
    if (builder == NULL || article == NULL) return;
    knowhow_columns_page_cells(builder, article);
    knowhow_columns_page_notes(builder, article);
    if (knowhow_columns_page_unread(article)) knowhow_columns_page_note(builder, "Must read");
}

void knowhow_columns_put_page(rows *builder, const knowhow_columns_page *page) {
    knowhow_columns_lines lines = {.builder = builder};
    uint32_t next = 0;
    if (builder == NULL || page == NULL || page->article == NULL) return;
    lines.first = knowhow_columns_page_first(page, &next);
    knowhow_columns_page_cells(builder, page->article);
    if (page->archived != 0u) knowhow_columns_page_note(builder, "Archived");
    knowhow_columns_page_notes(builder, page->article);
    if (page->archived == 0u && knowhow_columns_page_unread(page->article)) knowhow_columns_page_confirm(builder, page->article);
    knowhow_columns_page_walk(page, &lines);
    if (next != 0u) knowhow_columns_page_way(builder, page->article->article, next, "Read on");
    if (lines.first != 0u) knowhow_columns_page_way(builder, page->article->article, 0, "From the beginning");
}

void knowhow_columns_put_page_link(rows *builder, const knowhow_columns_link_item *link) {
    if (builder == NULL || link == NULL) return;
    rows_begin(builder, KNOWHOW_COLUMNS_SHAPE_PAGE_LINK);
    knowhow_columns_put_head(builder, link->article, link->has_text != 0u, link->title);
}
