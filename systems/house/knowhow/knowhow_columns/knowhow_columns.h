#ifndef SYSTEMS_HOUSE_KNOWHOW_KNOWHOW_COLUMNS_KNOWHOW_COLUMNS_H
#define SYSTEMS_HOUSE_KNOWHOW_KNOWHOW_COLUMNS_KNOWHOW_COLUMNS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/view/rows/rows.h"

enum {
    KNOWHOW_COLUMNS_SHAPE_ARTICLE = 2,
    KNOWHOW_COLUMNS_SHAPE_PIECE = 3,
    KNOWHOW_COLUMNS_SHAPE_HEADING = 4,
    KNOWHOW_COLUMNS_SHAPE_BODY = 5,
    KNOWHOW_COLUMNS_SHAPE_LINK = 6,
    KNOWHOW_COLUMNS_SHAPE_FOUND = 7,
    KNOWHOW_COLUMNS_SHAPE_VERSION = 8
};

enum {
    KNOWHOW_COLUMNS_UTC_OFFSET_S = 7200,
    KNOWHOW_COLUMNS_STALE_DAYS = 180,
    KNOWHOW_COLUMNS_SNIPPET_BEFORE = 40,
    KNOWHOW_COLUMNS_SNIPPET_BYTES = 120,
    KNOWHOW_COLUMNS_TAGS_SHOWN = 240
};

typedef struct knowhow_columns_article {
    core_str_t title;
    core_str_t tags;
    core_str_t editor_name;
    uint32_t article;
    uint32_t version;
    uint32_t editor;
    int32_t changed_day;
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

int32_t knowhow_columns_today(int64_t time_us);
bool knowhow_columns_stale(int32_t checked_day, int64_t created_us, int32_t today);
uint32_t knowhow_columns_boundary(core_str_t text, uint32_t place);
bool knowhow_columns_span(core_str_t slice, core_str_t needle, uint32_t *start, uint32_t *finish);
bool knowhow_columns_tag_listed(core_str_t tags, core_str_t tag);
bool knowhow_columns_text_holds(core_str_t text, bool body);
uint32_t knowhow_columns_sort(const knowhow_columns_order *order, uint32_t count);

void knowhow_columns_put_article(rows *builder, const knowhow_columns_article *article);
void knowhow_columns_put_hit(rows *builder, const knowhow_columns_hit *hit);
void knowhow_columns_put_day(rows *builder, uint8_t key, int32_t day);
void knowhow_columns_put_time(rows *builder, uint8_t key, int64_t time_us);

extern const rows_table knowhow_columns_list_table;
extern const rows_table knowhow_columns_found_table;

#endif
