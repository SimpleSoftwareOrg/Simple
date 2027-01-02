#ifndef LIB_VIEW_ROWS_ROWS_H
#define LIB_VIEW_ROWS_ROWS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jw/jw.h"
#include "lib/mod/call/catalog/call_catalog.h"

enum {
    ROWS_TAIL_MAX = 65488,
    ROWS_TEXT_MAX = 32768,
    ROWS_TAG_ROW = 1,
    ROWS_TAG_LITERAL = 2,
    ROWS_TAG_TEXT = 3,
    ROWS_TAG_UNSIGNED = 4,
    ROWS_TAG_SIGNED = 5,
    ROWS_TAG_CENTS = 6,
    ROWS_TAG_SPACED = 7,
    ROWS_TAG_MASKED = 8,
    ROWS_TAG_DATA_TEXT = 9,
    ROWS_TAG_DATA_NUMBER = 10,
    ROWS_TAG_DATA_SIGNED = 11,
    ROWS_TAG_DATA_CENTS = 12,
    ROWS_MASK_SPACE = 1,
    ROWS_MASK_QUESTION = 2,
    ROWS_LEVELS_MAX = 4,
    ROWS_DIGITS_BYTES = 24,
    ROWS_SHAPE_REST = 65535,
    ROWS_LOOK_BIT = 62,
    ROWS_LOOK_MARK = 3,
    ROWS_PAGE_ROWS = 40,
    ROWS_BOUND_WORDS = 2,
    ROWS_BOUND_COLUMNS = 128,
    ROWS_BOUND_ROWS = 64,
    ROWS_FIELD_WORDS_MAX = 400
};

typedef enum {
    ROWS_FIELD_NONE = 0,
    ROWS_FIELD_WORDS = 1,
    ROWS_FIELD_MONEY = 2,
    ROWS_FIELD_CHOICE = 3,
    ROWS_FIELD_YES = 4,
    ROWS_FIELD_NUMBER = 5
} rows_field_kind;

typedef enum { ROWS_RENDERED = 0, ROWS_MALFORMED, ROWS_TOO_LONG } rows_render_rc;

typedef enum {
    ROWS_COLUMN_WORDS = 1,
    ROWS_COLUMN_IDENTITY = 2,
    ROWS_COLUMN_PICTURE = 3,
    ROWS_COLUMN_SWITCH = 4,
    ROWS_COLUMN_NUMBER = 5,
    ROWS_COLUMN_MONEY = 6,
    ROWS_COLUMN_DAY = 7,
    ROWS_COLUMN_MOMENT = 8,
    ROWS_COLUMN_CLOCK = 9,
    ROWS_COLUMN_STATE = 10,
    ROWS_COLUMN_LINK = 11
} rows_column_kind;

typedef enum { ROWS_PLAIN_DAY = 17, ROWS_PLAIN_MOMENT = 18, ROWS_PLAIN_CLOCK = 19 } rows_plain_kind;

typedef enum {
    ROWS_RANK_ALWAYS = 1,
    ROWS_RANK_WIDE = 2,
    ROWS_RANK_THING = 3
} rows_column_rank;

typedef enum {
    ROWS_CLASS_OPEN = 1,
    ROWS_CLASS_STAFF = 2,
    ROWS_CLASS_PAY = 3,
    ROWS_CLASS_MONEY = 4,
    ROWS_CLASS_GUEST = 5,
    ROWS_CLASS_CONTACT = 6,
    ROWS_CLASS_SPECIAL = 7,
    ROWS_CLASS_ACCOUNT = 8,
    ROWS_CLASS_SIGNIN = 9
} rows_column_class;

typedef struct rows_page rows_page;

typedef struct rows {
    unsigned char *bytes;
    uint32_t capacity;
    uint32_t used;
    uint32_t shown;
    uint32_t column;
    uint16_t rows;
    bool counting;
    bool overflow;
    bool flat;
    bool data;
    uint16_t shape;
    rows_page *page;
    const struct rows_table *open_table;
    uint32_t classes_left_out;
    uint8_t reserved[4];
} rows;

typedef void (*rows_fill_fn)(rows *builder, const void *subject);

typedef struct rows_start {
    core_str_t after;
    uint32_t before;
    bool found;
    uint8_t reserved[3];
} rows_start;

typedef struct rows_reply {
    rows_fill_fn fill;
    const void *subject;
    uint8_t is_error;
    uint8_t reserved[3];
    uint32_t classes_left_out;
    rows_fill_fn fill_data;
    const struct rows_table *table;
    rows_start *start;
} rows_reply;

typedef struct rows_field {
    const char *name;
    uint16_t shape;
    uint8_t key;
    uint8_t kind;
    uint8_t rank;
    uint8_t class;
    uint8_t words_of;
    uint8_t whole;
    uint8_t field;
    uint8_t reserved;
    uint16_t field_bytes;
    const char *label;
    const char *thing;
    const char *fact;
    const char *states;
    const char *with;
} rows_field;

typedef struct rows_list {
    const char *name;
    uint16_t shape;
    uint16_t parent;
    uint8_t row_limit;
    uint8_t reserved[3];
} rows_list;

typedef struct rows_left {
    const char *words;
    uint16_t shape;
    uint8_t key;
    bool whole;
    uint8_t reserved[4];
} rows_left;

typedef struct rows_table {
    const rows_field *columns;
    const rows_list *lists;
    const rows_left *left;
    uint16_t shape;
    uint16_t column_count;
    uint16_t list_count;
    uint16_t left_count;
} rows_table;

typedef struct rows_data {
    const unsigned char *tail;
    const rows_table *table;
    uint32_t bytes;
    uint8_t reserved[4];
} rows_data;

typedef struct rows_place {
    uint32_t start;
    uint32_t end;
} rows_place;

typedef core_str_t (*rows_words_fn)(void *context, uint8_t kind, core_str_t text);

typedef core_str_t (*rows_told_fn)(void *context, uint8_t kind, int64_t value);

typedef core_str_t (*rows_led_fn)(void *context, core_str_t link);

typedef struct rows_words {
    char *place;
    size_t capacity;
    rows_words_fn shown;
    void *context;
    core_str_t broken;
    rows_told_fn told;
    rows_led_fn led;
    rows_words_fn shown_whole;
} rows_words;

typedef struct rows_bound {
    uint64_t columns[ROWS_BOUND_WORDS];
    uint64_t rows;
    uint32_t classes_left_out;
    uint8_t reserved[4];
} rows_bound;

typedef struct rows_source {
    const char *read;
    const rows_table *table;
} rows_source;

typedef struct rows_closed {
    const char *tool;
    const char *except;
    const char *why;
} rows_closed;

typedef struct rows_sources {
    const rows_closed *closed;
    const rows_source *sources;
    uint32_t closed_count;
    uint32_t source_count;
} rows_sources;

typedef enum { ROWS_SOURCES_SOUND = 0, ROWS_SOURCES_CLOSED_LIST, ROWS_SOURCES_SOURCE } rows_sources_rc;

void rows_begin(rows *builder, uint16_t shape);
void rows_literal(rows *builder, const char *literal);
void rows_text(rows *builder, uint8_t key, core_str_t text);
void rows_unsigned(rows *builder, uint8_t key, uint64_t value);
void rows_signed(rows *builder, uint8_t key, int64_t value);
void rows_cents(rows *builder, uint8_t key, int64_t cents);

void rows_text_spaced(rows *builder, uint8_t key, core_str_t text);
void rows_text_masked(rows *builder, uint8_t key, core_str_t text, uint8_t rule);
void rows_pad_to(rows *builder, uint32_t column);
void rows_unsigned_right(rows *builder, uint8_t key, uint64_t value, uint32_t end);
void rows_signed_right(rows *builder, uint8_t key, int64_t value, uint32_t end);
void rows_cents_right(rows *builder, uint8_t key, int64_t cents, uint32_t end);
__attribute__((warn_unused_result)) uint32_t rows_shown(const rows *builder);
__attribute__((warn_unused_result)) uint32_t rows_column(const rows *builder);
void rows_restore(rows *builder, const rows *mark);

__attribute__((warn_unused_result)) uint32_t rows_prepare(const rows_reply *reply, uint64_t conn, call_reply *fixed);
void rows_fill(const rows_reply *reply, unsigned char *tail, uint32_t bytes);
void rows_fill_asked(const rows_reply *reply, const call_reply *fixed, unsigned char *tail);
__attribute__((warn_unused_result)) bool rows_looked(uint64_t conn);
__attribute__((warn_unused_result)) const char *rows_look_why(const call_reply *fixed);
__attribute__((warn_unused_result)) rows_render_rc rows_render(const unsigned char *tail, uint32_t bytes, core_buf_t *text);

void rows_text_data(rows *builder, uint8_t key, core_str_t text);
void rows_unsigned_data(rows *builder, uint8_t key, uint64_t value);
void rows_signed_data(rows *builder, uint8_t key, int64_t value);
void rows_cents_data(rows *builder, uint8_t key, int64_t cents);
void rows_rest(rows *builder, uint16_t shape, uint64_t count);
__attribute__((warn_unused_result)) bool rows_collect(const rows_reply *reply, unsigned char *place, uint32_t capacity, uint32_t *bytes);

__attribute__((warn_unused_result)) bool rows_table_sound(const rows_table *table);
__attribute__((warn_unused_result)) bool rows_table_told(const rows_table *table);
__attribute__((warn_unused_result)) bool rows_table_facts(const rows_table *table);
__attribute__((warn_unused_result)) const rows_field *rows_fact_beside(const rows_table *table, const rows_field *column, core_str_t name);
__attribute__((warn_unused_result)) bool rows_state_known(const rows_field *column, core_str_t word);
__attribute__((warn_unused_result)) bool rows_state_next(core_str_t *left, core_str_t *word);
__attribute__((warn_unused_result)) const rows_field *rows_table_column(const rows_table *table, uint32_t shape, core_str_t name);
__attribute__((warn_unused_result)) const rows_list *rows_table_list(const rows_table *table, uint32_t parent, core_str_t name);

__attribute__((warn_unused_result)) bool rows_data_open(rows_data *data, const unsigned char *tail, uint32_t bytes, const rows_table *table);
__attribute__((warn_unused_result)) bool rows_data_next(const rows_data *data, rows_place *place);
__attribute__((warn_unused_result)) core_str_t rows_data_text(const rows_data *data, rows_place place, core_str_t name, char digits[ROWS_DIGITS_BYTES]);
__attribute__((warn_unused_result)) bool rows_data_number(const rows_data *data, rows_place place, core_str_t name, int64_t *value);
__attribute__((warn_unused_result)) bool rows_data_write(const rows_data *data, rows_place place, const rows_words *words, json_writer_t *writer);
__attribute__((warn_unused_result)) bool rows_data_write_bound(const rows_data *data, const rows_bound *bound, const rows_words *words, json_writer_t *writer);
__attribute__((warn_unused_result)) bool rows_data_closed(const rows_data *data, uint32_t classes_left_out);
__attribute__((warn_unused_result)) bool rows_bound_misses(const rows_table *table, const rows_bound *bound);
__attribute__((warn_unused_result)) uint64_t rows_data_rest(const rows_data *data, rows_place place, uint16_t shape);
__attribute__((warn_unused_result)) uint32_t rows_data_after(const rows_data *data, uint32_t kept);
__attribute__((warn_unused_result)) bool rows_data_unnamed(const rows_data *data, rows_place *found);
__attribute__((warn_unused_result)) bool rows_table_ids(const rows_table *table, uint32_t shape);
__attribute__((warn_unused_result)) bool rows_data_idless(const rows_data *data, rows_place *found);

__attribute__((warn_unused_result)) const char *rows_closed_why(const rows_closed *closed, uint32_t count, core_str_t read);
__attribute__((warn_unused_result)) rows_sources_rc rows_sources_check(const rows_sources *all, uint32_t *place);

#endif
