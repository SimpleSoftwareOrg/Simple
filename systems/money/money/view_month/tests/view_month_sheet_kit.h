#ifndef SYSTEMS_MONEY_MONEY_VIEW_MONTH_TESTS_VIEW_MONTH_SHEET_KIT_H
#define SYSTEMS_MONEY_MONEY_VIEW_MONTH_TESTS_VIEW_MONTH_SHEET_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/money/view_month/view_month_sheet.h"

void view_month_test_reset(int32_t first);
__attribute__((warn_unused_result)) costs_month *view_month_test_month(void);
__attribute__((warn_unused_result)) costs_book *view_month_test_book(void);
__attribute__((warn_unused_result)) money_venue_venue *view_month_test_venue(void);
__attribute__((warn_unused_result)) uint32_t view_month_test_line(const char *name, uint8_t how, uint8_t result);
void view_month_test_line_name(uint32_t line, const char *name, size_t length);
void view_month_test_event(uint8_t number, int32_t day, const char *name);
void view_month_test_event_cancel(uint8_t number);
__attribute__((warn_unused_result)) uint32_t view_month_test_collect(int32_t first, bool *accepted);
__attribute__((warn_unused_result)) const char *view_month_test_written(int32_t first);
__attribute__((warn_unused_result)) bool view_month_test_says(const char *json, const char *words);

#endif
