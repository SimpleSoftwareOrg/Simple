#ifndef SYSTEMS_MONEY_MONEY_VIEW_TABLE_TESTS_VIEW_TABLE_SHEET_KIT_H
#define SYSTEMS_MONEY_MONEY_VIEW_TABLE_TESTS_VIEW_TABLE_SHEET_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/money/view_table/view_table_sheet.h"

enum { TABLE_TEST_FIRST = 20819, TABLE_TEST_SINCE = 20800 };

typedef struct table_test_entry {
    uint32_t line;
    int32_t day;
    uint8_t event;
    int64_t cents;
} table_test_entry;

typedef struct table_test_ask {
    int32_t first;
    int32_t tonight;
    uint32_t part;
    core_str_t after;
} table_test_ask;

extern costs_book table_test_book;
extern money_venue_venue table_test_venue;
extern money_sales_shared_sales table_test_sales;
extern costs_month table_test_month;
extern costs_gaps table_test_gaps;
extern view_table_scratch table_test_scratch;
extern unsigned char table_test_reply[ROWS_TAIL_MAX];

void table_test_reset(void);
void table_test_id(uint8_t identity[MONEY_COSTS_ID_BYTES], uint8_t number);
__attribute__((warn_unused_result)) uint32_t table_test_line(const char *name, uint8_t how, uint8_t result);
void table_test_line_name(uint32_t line, const char *name, size_t length);
void table_test_rate(uint32_t line, int32_t since_day, int64_t cents, bool estimated);
void table_test_usual(uint32_t line, int32_t since_day, uint32_t quarters);
void table_test_position(uint32_t line, uint8_t position);
void table_test_entry_add(table_test_entry given);
void table_test_vat(uint16_t bar, uint16_t door, uint8_t said);
void table_test_sales_add(int32_t day, int64_t bar, int64_t door);
void table_test_event(uint8_t number, int32_t day, const char *name, uint8_t series);
void table_test_event_cancel(uint8_t number);
void table_test_reckon(int32_t first, int32_t tonight);
__attribute__((warn_unused_result)) uint32_t table_test_collect_after(const table_test_ask *ask, bool *accepted);
__attribute__((warn_unused_result)) uint32_t table_test_collect(int32_t first, int32_t tonight, uint32_t part, bool *accepted);
__attribute__((warn_unused_result)) const char *table_test_written_after(int32_t first, int32_t tonight, uint32_t part, core_str_t after);
__attribute__((warn_unused_result)) const char *table_test_written(int32_t first, int32_t tonight, uint32_t part);
__attribute__((warn_unused_result)) bool table_test_says(const char *json, const char *words);

#endif
