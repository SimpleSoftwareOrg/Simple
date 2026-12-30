#ifndef SYSTEMS_HOUSE_KNOWHOW_KNOWHOW_COLUMNS_KNOWHOW_COLUMNS_H
#define SYSTEMS_HOUSE_KNOWHOW_KNOWHOW_COLUMNS_KNOWHOW_COLUMNS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/view/rows/rows.h"

enum {
    KNOWHOW_COLUMNS_SHAPE_LINE = 1,
    KNOWHOW_COLUMNS_TEXT_KEY = 1,
    KNOWHOW_COLUMNS_NUMBER_KEY = 2
};

enum {
    KNOWHOW_COLUMNS_SHAPE_ARTICLE = 2,
    KNOWHOW_COLUMNS_SHAPE_PIECE = 3,
    KNOWHOW_COLUMNS_SHAPE_HEADING = 4,
    KNOWHOW_COLUMNS_SHAPE_BODY = 5,
    KNOWHOW_COLUMNS_SHAPE_LINK = 6,
    KNOWHOW_COLUMNS_SHAPE_FOUND = 7,
    KNOWHOW_COLUMNS_SHAPE_VERSION = 8,
    KNOWHOW_COLUMNS_SHAPE_PAGE = 9,
    KNOWHOW_COLUMNS_SHAPE_PAGE_ARTICLE = 10,
    KNOWHOW_COLUMNS_SHAPE_PAGE_LINE = 11,
    KNOWHOW_COLUMNS_SHAPE_PAGE_LINK = 12
};

enum {
    KNOWHOW_COLUMNS_KEY_ID = 1,
    KNOWHOW_COLUMNS_KEY_OPEN = 2,
    KNOWHOW_COLUMNS_KEY_TITLE = 3,
    KNOWHOW_COLUMNS_KEY_TAGS = 4,
    KNOWHOW_COLUMNS_KEY_ACCESS = 5,
    KNOWHOW_COLUMNS_KEY_CHANGED = 6,
    KNOWHOW_COLUMNS_KEY_BY = 7,
    KNOWHOW_COLUMNS_KEY_VERSION = 8,
    KNOWHOW_COLUMNS_KEY_CHECK = 9,
    KNOWHOW_COLUMNS_KEY_READ = 10,
    KNOWHOW_COLUMNS_KEY_FOR_WHOM = 11
};

enum {
    KNOWHOW_COLUMNS_KEY_WORDS = 2,
    KNOWHOW_COLUMNS_KEY_LINK_STATE = 4,
    KNOWHOW_COLUMNS_KEY_LINK_STATE_WORDS = 5,
    KNOWHOW_COLUMNS_KEY_TAP = 25,
    KNOWHOW_COLUMNS_KEY_THING = 26,
    KNOWHOW_COLUMNS_KEY_SEEN = 27
};

enum {
    KNOWHOW_COLUMNS_FACT_OWNERS_ONLY = 30,
    KNOWHOW_COLUMNS_FACT_TO_READ = 31,
    KNOWHOW_COLUMNS_FACT_TO_READ_COUNT = 32,
    KNOWHOW_COLUMNS_FACT_ARTICLE_NUMBER = 33,
    KNOWHOW_COLUMNS_FACT_SAY_TITLE = 34,
    KNOWHOW_COLUMNS_FACT_ARCHIVED = 35,
    KNOWHOW_COLUMNS_FACT_ASKED = 36,
    KNOWHOW_COLUMNS_FACT_HAS_READ = 37,
    KNOWHOW_COLUMNS_FACT_FOR_EVERYONE = 38,
    KNOWHOW_COLUMNS_FACT_FOR_YOU = 39,
    KNOWHOW_COLUMNS_FACT_FOR_BAR = 40,
    KNOWHOW_COLUMNS_FACT_FOR_DOOR = 41,
    KNOWHOW_COLUMNS_FACT_FOR_POSITIONS = 42,
    KNOWHOW_COLUMNS_FACT_CHANGED_SINCE = 43,
    KNOWHOW_COLUMNS_FACT_CONFIRM = 44,
    KNOWHOW_COLUMNS_FACT_TO_CONFIRM = 45,
    KNOWHOW_COLUMNS_FACT_TO_NEXT = 46,
    KNOWHOW_COLUMNS_FACT_TO_START = 47,
    KNOWHOW_COLUMNS_FACT_OTHER_YEAR = 48,
    KNOWHOW_COLUMNS_FACT_MORE_TAGS = 49
};

enum {
    KNOWHOW_COLUMNS_UTC_OFFSET_S = 7200,
    KNOWHOW_COLUMNS_STALE_DAYS = 180,
    KNOWHOW_COLUMNS_SNIPPET_BEFORE = 40,
    KNOWHOW_COLUMNS_SNIPPET_BYTES = 120,
    KNOWHOW_COLUMNS_TAGS_SHOWN = 240,
    KNOWHOW_COLUMNS_READERS_SHOWN = 400,
    KNOWHOW_COLUMNS_LOOK_BYTES = 2400,
    KNOWHOW_COLUMNS_LOOK_PIECES = 40,
    KNOWHOW_COLUMNS_PAGE_LINES = 40,
    KNOWHOW_COLUMNS_PAGE_BYTES = 6000,
    KNOWHOW_COLUMNS_PIECE_MAX = 4095,
    KNOWHOW_COLUMNS_PIECE_ROOM = 832
};

typedef struct knowhow_columns_article {
    core_str_t title;
    core_str_t tags;
    core_str_t editor_name;
    uint32_t article;
    uint32_t version;
    uint32_t editor;
    int32_t changed_day;
    int32_t today_day;
    uint32_t to_read_count;
    uint8_t has_text;
    uint8_t owners_only;
    uint8_t checked;
    uint8_t stale;
    uint8_t asked;
    uint8_t read;
    uint8_t everyone;
    uint8_t you;
    uint8_t bar;
    uint8_t door;
    uint8_t positions;
    uint8_t reserved[5];
} knowhow_columns_article;

typedef struct knowhow_columns_hit {
    core_str_t title;
    core_str_t slice;
    core_str_t needle;
    uint32_t article;
    uint32_t hits;
    uint8_t has_text;
    uint8_t reserved[7];
} knowhow_columns_hit;

typedef struct knowhow_columns_order {
    void *context;
    bool (*before)(const void *context, uint32_t left, uint32_t right);
    void (*swap)(void *context, uint32_t left, uint32_t right);
} knowhow_columns_order;

typedef struct knowhow_columns_head {
    core_str_t title;
    core_str_t editor_name;
    int64_t time_us;
    uint32_t article;
    uint32_t version;
    uint32_t latest;
    uint32_t editor;
    uint16_t category;
    uint8_t owners_only;
    uint8_t restored;
    uint8_t reserved[4];
} knowhow_columns_head;

typedef struct knowhow_columns_body_page {
    core_str_t body;
    uint32_t article;
    uint32_t version;
    uint32_t offset;
    uint32_t room;
} knowhow_columns_body_page;

typedef struct knowhow_columns_checked {
    core_str_t checker_name;
    int64_t created_us;
    uint32_t checker;
    uint32_t checked_version;
    int32_t checked_day;
    int32_t today;
} knowhow_columns_checked;

typedef struct knowhow_columns_steps_at {
    core_str_t steps;
    uint32_t start;
    uint32_t number;
    uint8_t continued;
    uint8_t reserved[7];
} knowhow_columns_steps_at;

typedef struct knowhow_columns_piece_info {
    uint32_t total;
    uint32_t start;
    uint16_t bytes;
    uint16_t number;
    uint8_t kind;
    uint8_t found;
    uint8_t continued;
    uint8_t is_step;
} knowhow_columns_piece_info;

typedef struct knowhow_columns_list_line {
    core_str_t title;
    core_str_t editor_name;
    int64_t changed_us;
    uint32_t article;
    uint32_t version;
    uint32_t editor;
    uint16_t category;
    uint8_t owners_only;
    uint8_t stale;
    uint8_t archived;
    uint8_t required;
    uint8_t reserved[2];
} knowhow_columns_list_line;

typedef struct knowhow_columns_version_line {
    core_str_t editor_name;
    core_str_t store_state;
    int64_t time_us;
    uint32_t version;
    uint32_t editor;
    uint32_t total_bytes;
    uint8_t restored;
    uint8_t reserved[3];
} knowhow_columns_version_line;

typedef struct knowhow_columns_link_item {
    core_str_t title;
    uint32_t article;
    uint8_t has_text;
    uint8_t archived;
    uint8_t reserved[2];
} knowhow_columns_link_item;

typedef struct knowhow_columns_detail {
    const knowhow_columns_article *article;
    core_str_t steps;
    core_str_t body;
    core_str_t checker_name;
    core_str_t readers;
    char *plain_buf;
    size_t plain_room;
    uint32_t checker;
    uint32_t checked_version;
    int32_t checked_day;
    uint32_t start_piece;
    uint32_t *walked_out;
    uint32_t *plain_out;
    uint8_t archived;
    uint8_t may_change;
    uint8_t reserved[6];
} knowhow_columns_detail;

typedef struct knowhow_columns_page {
    const knowhow_columns_article *article;
    core_str_t steps;
    core_str_t body;
    char *plain;
    size_t plain_room;
    uint32_t line;
    uint32_t begun;
    uint8_t archived;
    uint8_t may_press;
    uint8_t has_read;
    uint8_t reserved[5];
} knowhow_columns_page;

__attribute__((warn_unused_result)) int32_t knowhow_columns_day(int64_t now_utc);
__attribute__((warn_unused_result)) int32_t knowhow_columns_today(int64_t time_us);
__attribute__((warn_unused_result)) bool knowhow_columns_stale(int32_t checked_day, int64_t created_us, int32_t today);
__attribute__((warn_unused_result)) uint32_t knowhow_columns_boundary(core_str_t text, uint32_t place);
__attribute__((warn_unused_result)) uint32_t knowhow_columns_letter_start(core_str_t body, uint32_t offset);
__attribute__((warn_unused_result)) bool knowhow_columns_span(core_str_t slice, core_str_t needle, uint32_t *start, uint32_t *finish);
__attribute__((warn_unused_result)) bool knowhow_columns_tag_listed(core_str_t tags, core_str_t tag);
__attribute__((warn_unused_result)) bool knowhow_columns_text_holds(core_str_t text, bool body);
__attribute__((warn_unused_result)) uint32_t knowhow_columns_sort(const knowhow_columns_order *order, uint32_t count);
__attribute__((warn_unused_result)) uint32_t knowhow_columns_find_piece(core_str_t steps, core_str_t body, uint32_t target,
                                                                        knowhow_columns_piece_info *info);
__attribute__((warn_unused_result)) bool knowhow_columns_add_reader(core_buf_t *buffer, core_str_t name, uint32_t person);

void knowhow_columns_put_article(rows *builder, const knowhow_columns_article *article);
void knowhow_columns_put_article_cells(rows *builder, const knowhow_columns_article *article);
void knowhow_columns_put_detail(rows *builder, const knowhow_columns_detail *detail);
void knowhow_columns_put_link_row(rows *builder, const knowhow_columns_link_item *link);
void knowhow_columns_put_page_row(rows *builder, const knowhow_columns_article *article);
void knowhow_columns_put_page(rows *builder, const knowhow_columns_page *page);
void knowhow_columns_put_page_link(rows *builder, const knowhow_columns_link_item *link);
void knowhow_columns_put_hit(rows *builder, const knowhow_columns_hit *hit);
void knowhow_columns_put_day(rows *builder, uint8_t key, int32_t day);
void knowhow_columns_put_time(rows *builder, uint8_t key, int64_t time_us);
void knowhow_columns_put_name(rows *builder, core_str_t name, uint32_t person);
void knowhow_columns_put_head_line(rows *builder, const knowhow_columns_head *head);
void knowhow_columns_put_tags_line(rows *builder, core_str_t tags);
void knowhow_columns_put_steps(rows *builder, core_str_t steps);
void knowhow_columns_put_steps_from(rows *builder, const knowhow_columns_steps_at *at_step);
void knowhow_columns_put_body_page(rows *builder, const knowhow_columns_body_page *page);
void knowhow_columns_put_checked(rows *builder, const knowhow_columns_checked *checked);
void knowhow_columns_put_own_read(rows *builder, bool read, bool asked, uint32_t version);
void knowhow_columns_put_snippet_line(rows *builder, core_str_t slice, core_str_t needle);
void knowhow_columns_put_search_head(rows *builder, core_str_t needle, uint32_t count);
void knowhow_columns_put_positions(rows *builder, uint32_t positions, const char *between);
void knowhow_columns_put_roles(rows *builder, uint8_t roles, const char *between);
void knowhow_columns_put_list_line(rows *builder, const knowhow_columns_list_line *line);
void knowhow_columns_put_list_more(rows *builder, uint32_t next);
void knowhow_columns_put_version_line_item(rows *builder, const knowhow_columns_version_line *line);
void knowhow_columns_put_link_line(rows *builder, const knowhow_columns_link_item *link);
void knowhow_columns_put_restored_line(rows *builder, uint32_t article, uint32_t from_version, uint32_t into_version);

extern const rows_table knowhow_columns_list_table;
extern const rows_table knowhow_columns_found_table;
extern const rows_table knowhow_columns_get_table;

#endif
