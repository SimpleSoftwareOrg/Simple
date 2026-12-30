#ifndef LIB_VIEW_ROWS_SRC_ROWS_INTERNAL_H
#define LIB_VIEW_ROWS_SRC_ROWS_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/view/rows/rows.h"

enum {
    ROWS_SHAPE_AT = 1,
    ROWS_TEXT_LENGTH_AT = 2,
    ROWS_VALUE_AT = 2,
    ROWS_RULE_AT = 2,
    ROWS_MASKED_LENGTH_AT = ROWS_RULE_AT + 1,
    ROWS_SIGN_BIT = 63,
    ROWS_ROW_BYTES = 3,
    ROWS_LITERAL_HEAD_BYTES = 3,
    ROWS_TEXT_HEAD_BYTES = 4,
    ROWS_MASKED_HEAD_BYTES = 5,
    ROWS_NUMBER_BYTES = 10,
    ROWS_VALUE_BYTES = 8,
    ROWS_LENGTH_BYTES = 2,
    ROWS_LENGTH_MAX = 65535,
    ROWS_CENTS_PER_UNIT = 100,
    ROWS_FLAT_HEAD_BYTES = 6,
    ROWS_SHOWN_MAX = ROWS_TEXT_MAX - 1,
    ROWS_FIRST_PRINTABLE = 0x20,
    ROWS_DELETE_BYTE = 0x7F,
    ROWS_NUMBER_TEXT_BYTES = 24,
    ROWS_REST_BYTES = ROWS_ROW_BYTES + 2 * ROWS_NUMBER_BYTES,
    ROWS_KEYS_WORDS = 4,
    ROWS_KEYS_PER_WORD = 64,
    ROWS_PAGE_PLACES = 65,
    ROWS_PAGE_REST_BYTES = 4
};

struct rows_page {
    const rows_table *table;
    rows_start *start;
    uint32_t skipped;
    unsigned char rest[ROWS_PAGE_PLACES][ROWS_PAGE_REST_BYTES];
    uint8_t seen[ROWS_PAGE_PLACES];
    bool passing;
    uint8_t reserved[6];
};

typedef enum {
    ROWS_COPY_PLAIN = 0, ROWS_COPY_SPACED, ROWS_COPY_BLANK, ROWS_COPY_NUMBER,
    ROWS_COPY_MASK_SPACE, ROWS_COPY_MASK_QUESTION, ROWS_COPY_DATA
} rows_copy;

typedef struct rows_cell {
    unsigned char head[ROWS_NUMBER_BYTES];
    uint32_t head_bytes;
    rows_copy copy;
    core_str_t shown;
} rows_cell;

typedef struct rows_item {
    uint8_t tag;
    uint32_t size;
    uint32_t length;
    const unsigned char *payload;
    uint64_t value;
    uint8_t rule;
} rows_item;

typedef struct rows_order {
    const rows_data *data;
    const rows_bound *bound;
    const rows_words *words;
} rows_order;

__attribute__((warn_unused_result)) uint32_t rows_number_text(uint8_t tag, uint64_t raw, char shown[ROWS_NUMBER_TEXT_BYTES]);
__attribute__((warn_unused_result)) unsigned char rows_spaced_byte(unsigned char byte);
__attribute__((warn_unused_result)) unsigned char rows_mask_byte(uint8_t rule, unsigned char byte);
__attribute__((warn_unused_result)) bool rows_mask_known(uint8_t rule);
__attribute__((warn_unused_result)) uint64_t rows_load_le(const unsigned char *place, uint32_t width);
void rows_store_le(unsigned char *place, uint64_t value, uint32_t width);
void rows_put(rows *builder, const rows_cell *cell);
__attribute__((warn_unused_result)) bool rows_item_read(const unsigned char *tail, uint32_t bytes, uint32_t offset, rows_item *item);
__attribute__((warn_unused_result)) bool rows_item_is_data(const rows_item *item);
__attribute__((warn_unused_result)) unsigned char rows_item_byte(const rows_item *item, uint32_t position);
__attribute__((warn_unused_result)) uint8_t rows_item_number_tag(const rows_item *item);
__attribute__((warn_unused_result)) uint32_t rows_item_shape(const unsigned char *place);
__attribute__((warn_unused_result)) uint8_t rows_item_key(const unsigned char *place);
__attribute__((warn_unused_result)) bool rows_name_sound(core_str_t name);
void rows_page_start(rows_page *page, rows_start *start);
__attribute__((warn_unused_result)) bool rows_page_open(rows_page *page, const rows_table *table);
void rows_page_close(rows *builder, uint32_t level);
__attribute__((warn_unused_result)) bool rows_page_row(rows *builder, uint16_t shape);
void rows_page_rest(rows *builder, uint16_t shape, uint64_t count);
__attribute__((warn_unused_result)) bool rows_page_cell(rows *builder, const rows_cell *cell);
void rows_number_put(rows *builder, uint8_t tag, uint8_t key, uint64_t value);
void rows_row_put(rows *builder, uint16_t shape);
void rows_rest_put(rows *builder, uint32_t shape, uint64_t count);
__attribute__((warn_unused_result)) uint32_t rows_look_prepare(const rows_reply *reply, call_reply *fixed);
void rows_fill_text(const rows_reply *reply, unsigned char *tail, uint32_t bytes);
__attribute__((warn_unused_result)) bool rows_id_named(core_str_t name);
__attribute__((warn_unused_result)) bool rows_id_plain(core_str_t text);
__attribute__((warn_unused_result)) bool rows_fact_sound(const rows_field *column);
__attribute__((warn_unused_result)) bool rows_with_sound(const rows_table *table, const rows_field *column);
__attribute__((warn_unused_result)) bool rows_fact_write(const rows_words *words, const rows_field *column, const rows_item *item, json_writer_t *writer);
__attribute__((warn_unused_result)) bool rows_field_sound(const rows_field *column);
__attribute__((warn_unused_result)) bool rows_kind_takes(uint8_t kind, const rows_item *item);
__attribute__((warn_unused_result)) bool rows_item_negative(const rows_item *item);
__attribute__((warn_unused_result)) bool rows_item_exact(const rows_item *item);
__attribute__((warn_unused_result)) bool rows_link_sound(core_str_t text);
__attribute__((warn_unused_result)) bool rows_letters_good(core_str_t text);
__attribute__((warn_unused_result)) bool rows_write_told(const rows_words *words, uint8_t kind, const rows_item *item, json_writer_t *writer);
void rows_kind_write(const rows_words *words, uint8_t kind, const rows_item *item, json_writer_t *writer);
__attribute__((warn_unused_result)) bool rows_left_row(const rows_table *table, uint32_t shape);
__attribute__((warn_unused_result)) bool rows_left_cell(const rows_table *table, uint32_t shape, uint8_t key);
__attribute__((warn_unused_result)) bool rows_left_words(const rows_table *table, uint32_t shape, core_str_t words);
__attribute__((warn_unused_result)) bool rows_left_sound(const rows_table *table, const rows_left *left);
__attribute__((warn_unused_result)) bool rows_only_layout(core_str_t words);
__attribute__((warn_unused_result)) bool rows_key_first(uint64_t seen[ROWS_KEYS_WORDS], uint8_t key);
__attribute__((warn_unused_result)) bool rows_rest_read(const rows_data *data, uint32_t start, rows_item *shape, rows_item *count);
__attribute__((warn_unused_result)) uint32_t rows_shape_level(const rows_table *table, uint32_t shape);
__attribute__((warn_unused_result)) const rows_field *rows_column_of(const rows_table *table, uint32_t shape, uint8_t key);
__attribute__((warn_unused_result)) const rows_list *rows_list_of(const rows_table *table, uint32_t shape);
__attribute__((warn_unused_result)) bool rows_class_closed(uint32_t classes_left_out, uint8_t class);
__attribute__((warn_unused_result)) bool rows_shape_open(const rows_table *table, uint32_t classes_left_out, uint32_t shape);
__attribute__((warn_unused_result)) bool rows_cell_open(const rows *builder, const rows_cell *cell);
__attribute__((warn_unused_result)) bool rows_bound_column(const rows_table *table, const rows_bound *bound, const rows_field *column);
__attribute__((warn_unused_result)) bool rows_bound_list(const rows_table *table, const rows_bound *bound, const rows_list *list);
__attribute__((warn_unused_result)) bool rows_write_place(const rows_order *order, rows_place place, json_writer_t *writer);
__attribute__((warn_unused_result)) bool rows_place_good(const rows_data *data, rows_place place);
__attribute__((warn_unused_result)) bool rows_row_find(const rows_data *data, rows_place range, uint32_t shape, rows_place *found);

#endif
