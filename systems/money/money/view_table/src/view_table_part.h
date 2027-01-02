#ifndef SYSTEMS_MONEY_MONEY_VIEW_TABLE_SRC_VIEW_TABLE_PART_H
#define SYSTEMS_MONEY_MONEY_VIEW_TABLE_SRC_VIEW_TABLE_PART_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/money/money/view_table/view_table_sheet.h"

enum {
    VIEW_TABLE_SHAPE_ROOT = 1,
    VIEW_TABLE_NUMBER_FIELD_BYTES = 16,
    VIEW_TABLE_SHORTEST_MONTH = 28,
    VIEW_TABLE_EVENT_NAME_BYTES = 128
};

enum {
    VIEW_TABLE_KEY_ID = 1,
    VIEW_TABLE_KEY_DAY,
    VIEW_TABLE_KEY_NAME,
    VIEW_TABLE_KEY_CAME_IN,
    VIEW_TABLE_KEY_KNOWN_1,
    VIEW_TABLE_KEY_KNOWN_2,
    VIEW_TABLE_KEY_KNOWN_3,
    VIEW_TABLE_KEY_KNOWN_4,
    VIEW_TABLE_KEY_KNOWN_5,
    VIEW_TABLE_KEY_KNOWN_6,
    VIEW_TABLE_KEY_KNOWN_7,
    VIEW_TABLE_KEY_KNOWN_8,
    VIEW_TABLE_KEY_KNOWN_9,
    VIEW_TABLE_KEY_KNOWN_10,
    VIEW_TABLE_KEY_COST_1,
    VIEW_TABLE_KEY_COST_2,
    VIEW_TABLE_KEY_COST_3,
    VIEW_TABLE_KEY_COST_4,
    VIEW_TABLE_KEY_COST_5,
    VIEW_TABLE_KEY_COST_6,
    VIEW_TABLE_KEY_COST_7,
    VIEW_TABLE_KEY_COST_8,
    VIEW_TABLE_KEY_COST_9,
    VIEW_TABLE_KEY_COST_10,
    VIEW_TABLE_KEY_MISSING_1,
    VIEW_TABLE_KEY_MISSING_2,
    VIEW_TABLE_KEY_MISSING_3,
    VIEW_TABLE_KEY_MISSING_4,
    VIEW_TABLE_KEY_MISSING_5,
    VIEW_TABLE_KEY_MISSING_6,
    VIEW_TABLE_KEY_MISSING_7,
    VIEW_TABLE_KEY_MISSING_8,
    VIEW_TABLE_KEY_MISSING_9,
    VIEW_TABLE_KEY_MISSING_10,
    VIEW_TABLE_KEY_NUMBER_1,
    VIEW_TABLE_KEY_NUMBER_2,
    VIEW_TABLE_KEY_NUMBER_3,
    VIEW_TABLE_KEY_NUMBER_4,
    VIEW_TABLE_KEY_NUMBER_5,
    VIEW_TABLE_KEY_NUMBER_6,
    VIEW_TABLE_KEY_NUMBER_7,
    VIEW_TABLE_KEY_NUMBER_8,
    VIEW_TABLE_KEY_NUMBER_9,
    VIEW_TABLE_KEY_NUMBER_10,
    VIEW_TABLE_KEY_PLACE,
    VIEW_TABLE_KEY_UNIT,
    VIEW_TABLE_KEY_MISSING_COUNT,
    VIEW_TABLE_KEY_GAP,
    VIEW_TABLE_KEY_EACH,
    VIEW_TABLE_KEY_TOGETHER,
    VIEW_TABLE_KEY_LEFT_OUT,
    VIEW_TABLE_KEY_KNOWN,
    VIEW_TABLE_KEY_COST,
    VIEW_TABLE_KEY_MISSING,
    VIEW_TABLE_KEY_ESTIMATED,
    VIEW_TABLE_KEY_AMOUNT,
    VIEW_TABLE_KEY_GAP_NIGHTS,
    VIEW_TABLE_KEY_VAT_KNOWN
};

__attribute__((warn_unused_result)) uint32_t view_table_stored_lines(const costs_book *book);
__attribute__((warn_unused_result)) int32_t view_table_month_last(int32_t first);
__attribute__((warn_unused_result)) bool view_table_took_place(const costs_month_input *input, const costs_night_scratch *gathered, int32_t day);
__attribute__((warn_unused_result)) const costs_night_row *view_table_find_row(const costs_night *night, uint32_t line);
__attribute__((warn_unused_result)) bool view_table_cell_missing(const costs_gaps *gaps, uint32_t offset, uint32_t line);
__attribute__((warn_unused_result)) bool view_table_bill_missing(const costs_gaps *gaps, uint32_t line);
__attribute__((warn_unused_result)) bool view_table_line_vat_known(const costs_gaps *gaps, uint32_t line);
__attribute__((warn_unused_result)) bool view_table_line_priced(const costs_gaps *gaps, uint32_t line);
__attribute__((warn_unused_result)) bool view_table_bill_vat_known(const view_table_sheet_read *read, uint32_t line);
__attribute__((warn_unused_result)) uint32_t view_table_gap_nights(const costs_gap *gap);
void view_table_plan(const view_table_sheet_read *read);

void view_table_put_words(rows *builder, uint8_t key, const char *words);
void view_table_put_cents(rows *builder, uint8_t key, int64_t cents);
void view_table_put_switch(rows *builder, uint8_t key, bool holds);
void view_table_put_prefixed(rows *builder, const char *prefix, uint32_t number);
void view_table_put_line_name(rows *builder, const costs_book *book, uint32_t line);
void view_table_put_events(rows *builder, const money_venue_venue *venue, int32_t day);
__attribute__((warn_unused_result)) const char *view_table_unit_word(const costs_book *book, uint32_t line);

#endif
