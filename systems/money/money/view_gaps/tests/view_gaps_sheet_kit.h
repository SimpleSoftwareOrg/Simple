#ifndef SYSTEMS_MONEY_MONEY_VIEW_GAPS_TESTS_VIEW_GAPS_SHEET_KIT_H
#define SYSTEMS_MONEY_MONEY_VIEW_GAPS_TESTS_VIEW_GAPS_SHEET_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/money/view_gaps/view_gaps_sheet.h"

void view_gaps_test_reset(int32_t first);
__attribute__((warn_unused_result)) costs_month *view_gaps_test_month(void);
__attribute__((warn_unused_result)) costs_gaps *view_gaps_test_gaps(void);
__attribute__((warn_unused_result)) costs_book *view_gaps_test_book(void);
__attribute__((warn_unused_result)) money_venue_venue *view_gaps_test_venue(void);
__attribute__((warn_unused_result)) uint32_t view_gaps_test_line(const char *name, uint8_t how, uint8_t result);
void view_gaps_test_line_name(uint32_t line, const char *name, size_t length);
void view_gaps_test_event(uint8_t number, int32_t day, const char *name);
void view_gaps_test_event_cancel(uint8_t number);
__attribute__((warn_unused_result)) uint32_t view_gaps_test_collect(int32_t first, uint32_t part, bool *accepted);
__attribute__((warn_unused_result)) uint32_t view_gaps_test_collect_page(int32_t first, core_str_t after, uint32_t limit, bool *accepted);
__attribute__((warn_unused_result)) const char *view_gaps_test_written(int32_t first, uint32_t part);
__attribute__((warn_unused_result)) const char *view_gaps_test_written_open(int32_t first, uint32_t part, const view_gaps_open *open);
__attribute__((warn_unused_result)) const char *view_gaps_test_written_page(int32_t first, core_str_t after, uint32_t limit);
__attribute__((warn_unused_result)) uint64_t view_gaps_test_rest(int32_t first, core_str_t after, uint32_t limit);
__attribute__((warn_unused_result)) bool view_gaps_test_says(const char *json, const char *words);

#endif
