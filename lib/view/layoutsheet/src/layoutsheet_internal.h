#ifndef LIB_VIEW_LAYOUTSHEET_SRC_LAYOUTSHEET_INTERNAL_H
#define LIB_VIEW_LAYOUTSHEET_SRC_LAYOUTSHEET_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/view/layoutsheet/layoutsheet.h"

__attribute__((warn_unused_result)) layoutsheet_fault layoutsheet_refuse(layoutsheet_reason reason);
__attribute__((warn_unused_result)) layoutsheet_fault layoutsheet_within(size_t length, uint32_t most, layoutsheet_reason reason);
void layoutsheet_clear(layoutsheet *sheet, layoutsheet_reason reason);
__attribute__((warn_unused_result)) bool layoutsheet_next(core_str_t *rest, core_str_t *line);
__attribute__((warn_unused_result)) bool layoutsheet_begins(core_str_t line, const char *word);
__attribute__((warn_unused_result)) bool layoutsheet_is_plain(core_str_t line);
__attribute__((warn_unused_result)) bool layoutsheet_parse(core_str_t line, layoutsheet_setting *setting);
__attribute__((warn_unused_result)) bool layoutsheet_parse_drop(core_str_t line, layoutsheet_setting *setting);
__attribute__((warn_unused_result)) int32_t layoutsheet_compare(const layoutsheet_setting *left, const layoutsheet_setting *right);
__attribute__((warn_unused_result)) const layoutsheet_panel *layoutsheet_panel_of(const layoutsheet_rules *rules, core_str_t name);
__attribute__((warn_unused_result)) layoutsheet_reason layoutsheet_judge(const layoutsheet_rules *rules, const layoutsheet_setting *setting);
__attribute__((warn_unused_result)) uint32_t layoutsheet_first_gone(const layoutsheet_rules *rules, const layout *tree, uint32_t from);

#endif
