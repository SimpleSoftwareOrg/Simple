#ifndef LIB_VIEW_LAYOUTSHEET_SRC_LAYOUTSHEET_INTERNAL_H
#define LIB_VIEW_LAYOUTSHEET_SRC_LAYOUTSHEET_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/view/layoutsheet/layoutsheet.h"

layoutsheet_fault layoutsheet_refuse(layoutsheet_reason reason);
layoutsheet_fault layoutsheet_within(size_t length, uint32_t most, layoutsheet_reason reason);
void layoutsheet_clear(layoutsheet *sheet, layoutsheet_reason reason);
bool layoutsheet_next(core_str_t *rest, core_str_t *line);
bool layoutsheet_begins(core_str_t line, const char *word);
bool layoutsheet_is_plain(core_str_t line);
bool layoutsheet_parse(core_str_t line, layoutsheet_setting *setting);
bool layoutsheet_parse_drop(core_str_t line, layoutsheet_setting *setting);
int32_t layoutsheet_compare(const layoutsheet_setting *left, const layoutsheet_setting *right);
const layoutsheet_panel *layoutsheet_panel_of(const layoutsheet_rules *rules, core_str_t name);
layoutsheet_reason layoutsheet_judge(const layoutsheet_rules *rules, const layoutsheet_setting *setting);
uint32_t layoutsheet_first_gone(const layoutsheet_rules *rules, const layout *tree, uint32_t from);

#endif
