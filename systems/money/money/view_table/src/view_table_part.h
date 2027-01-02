#ifndef SYSTEMS_MONEY_MONEY_VIEW_TABLE_SRC_VIEW_TABLE_PART_H
#define SYSTEMS_MONEY_MONEY_VIEW_TABLE_SRC_VIEW_TABLE_PART_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/money/money/view_table/view_table_sheet.h"

enum {
    VIEW_TABLE_SHAPE_NIGHTS = 1,
    VIEW_TABLE_SHAPE_HEAD = 2,
    VIEW_TABLE_SHAPE_BILLS = 3,
    VIEW_TABLE_SHAPE_SUGS = 4,
    VIEW_TABLE_SHORTEST_MONTH = 28,
    VIEW_TABLE_EVENT_NAME_BYTES = 128,
    VIEW_TABLE_ORDER_PASSES = 2
};

enum {
    VIEW_TABLE_KEY_ID = 1,
    VIEW_TABLE_KEY_DAY,
    VIEW_TABLE_KEY_NAME,
    VIEW_TABLE_KEY_CAME_IN,
    VIEW_TABLE_KEY_COST_1,
    VIEW_TABLE_KEY_COST_2,
    VIEW_TABLE_KEY_COST_3,
    VIEW_TABLE_KEY_COST_4,
    VIEW_TABLE_KEY_COST_5,
    VIEW_TABLE_KEY_MISSING_1,
    VIEW_TABLE_KEY_MISSING_2,
    VIEW_TABLE_KEY_MISSING_3,
    VIEW_TABLE_KEY_MISSING_4,
    VIEW_TABLE_KEY_MISSING_5,
    VIEW_TABLE_KEY_NUMBER_1,
    VIEW_TABLE_KEY_NUMBER_2,
    VIEW_TABLE_KEY_NUMBER_3,
    VIEW_TABLE_KEY_NUMBER_4,
    VIEW_TABLE_KEY_NUMBER_5,
    VIEW_TABLE_KEY_PLACE,
    VIEW_TABLE_KEY_UNIT,
    VIEW_TABLE_KEY_MISSING_COUNT,
    VIEW_TABLE_KEY_MONTH_DAY,
    VIEW_TABLE_KEY_SUGGESTED,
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
    VIEW_TABLE_KEY_VAT_KNOWN,
    VIEW_TABLE_KEY_VAT,
    VIEW_TABLE_KEY_MISS_NIGHTS,
    VIEW_TABLE_KEY_NAME_1,
    VIEW_TABLE_KEY_NAME_2,
    VIEW_TABLE_KEY_NAME_3,
    VIEW_TABLE_KEY_NAME_4,
    VIEW_TABLE_KEY_NAME_5,
    VIEW_TABLE_KEY_UNIT_1,
    VIEW_TABLE_KEY_UNIT_2,
    VIEW_TABLE_KEY_UNIT_3,
    VIEW_TABLE_KEY_UNIT_4,
    VIEW_TABLE_KEY_UNIT_5,
    VIEW_TABLE_KEY_VAT_KNOWN_1,
    VIEW_TABLE_KEY_VAT_KNOWN_2,
    VIEW_TABLE_KEY_VAT_KNOWN_3,
    VIEW_TABLE_KEY_VAT_KNOWN_4,
    VIEW_TABLE_KEY_VAT_KNOWN_5,
    VIEW_TABLE_KEY_VAT_1,
    VIEW_TABLE_KEY_VAT_2,
    VIEW_TABLE_KEY_VAT_3,
    VIEW_TABLE_KEY_VAT_4,
    VIEW_TABLE_KEY_VAT_5,
    VIEW_TABLE_KEY_MISS_1,
    VIEW_TABLE_KEY_MISS_2,
    VIEW_TABLE_KEY_MISS_3,
    VIEW_TABLE_KEY_MISS_4,
    VIEW_TABLE_KEY_MISS_5,
    VIEW_TABLE_KEY_MORE_BILLS,
    VIEW_TABLE_KEY_PER,
    VIEW_TABLE_KEY_ENTRIES
};

__attribute__((warn_unused_result)) uint32_t view_table_stored_lines(const costs_book *book);
__attribute__((warn_unused_result)) int32_t view_table_month_last(int32_t first);
__attribute__((warn_unused_result)) bool view_table_took_place(const costs_month_input *input, const costs_night_scratch *gathered, int32_t day);
__attribute__((warn_unused_result)) const costs_night_row *view_table_find_row(const costs_night *night, uint32_t line);
__attribute__((warn_unused_result)) bool view_table_cell_missing(const costs_gaps *gaps, uint32_t offset, uint32_t line);
__attribute__((warn_unused_result)) bool view_table_day_has_gap(const costs_gaps *gaps, uint32_t offset);
__attribute__((warn_unused_result)) bool view_table_bill_missing(const costs_gaps *gaps, uint32_t line);
__attribute__((warn_unused_result)) bool view_table_line_vat_known(const costs_gaps *gaps, uint32_t line);
__attribute__((warn_unused_result)) bool view_table_line_priced(const costs_gaps *gaps, uint32_t line);
__attribute__((warn_unused_result)) bool view_table_bill_vat_known(const view_table_sheet_read *read, uint32_t line);
__attribute__((warn_unused_result)) uint32_t view_table_gap_nights(const costs_gap *gap);
__attribute__((warn_unused_result)) size_t view_table_night_id(int32_t day, const char head_id[VIEW_TABLE_HEAD_ID_BYTES],
                                                             char out[VIEW_TABLE_HEAD_ID_BYTES]);
__attribute__((warn_unused_result)) uint32_t view_table_find_after(const view_table_scratch *scratch,
                                                                   const char head_id[VIEW_TABLE_HEAD_ID_BYTES], core_str_t after);
void view_table_plan(const view_table_sheet_read *read);

void view_table_put_words(rows *builder, uint8_t key, const char *words);
void view_table_put_cents(rows *builder, uint8_t key, int64_t cents);
void view_table_put_switch(rows *builder, uint8_t key, bool holds);
void view_table_put_prefixed(rows *builder, const char *prefix, uint32_t number);
void view_table_put_line_name(rows *builder, const costs_book *book, uint32_t line);
void view_table_put_line_name_at(rows *builder, uint8_t key, const costs_book *book, uint32_t line);
void view_table_put_events(rows *builder, const money_venue_venue *venue, int32_t day);

#endif
