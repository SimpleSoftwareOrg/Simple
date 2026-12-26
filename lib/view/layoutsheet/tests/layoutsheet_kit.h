#ifndef LIB_VIEW_LAYOUTSHEET_TESTS_LAYOUTSHEET_KIT_H
#define LIB_VIEW_LAYOUTSHEET_TESTS_LAYOUTSHEET_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/view/layoutsheet/layoutsheet.h"

enum { LAYOUTSHEET_KIT_LAYOUT_LINE = 647, LAYOUTSHEET_KIT_LINE = 96, LAYOUTSHEET_KIT_SHEET = 2199 };

extern const layoutsheet_rules layoutsheet_kit_rules;

const layoutsheet *layoutsheet_kit_sheet(void);
const char *layoutsheet_kit_text(void);
layoutsheet_fault layoutsheet_kit_read(const char *text);
const char *layoutsheet_kit_again(const char *text);
layoutsheet_fault layoutsheet_kit_change(const char *text, const char *line);
const char *layoutsheet_kit_after(const char *text, const char *line);

typedef struct layoutsheet_walked {
    uint32_t sheets;
    uint32_t with_gone;
    uint32_t settings;
    uint32_t layouts;
    uint32_t drops;
    uint32_t refused;
} layoutsheet_walked;

bool layoutsheet_kit_reads_back(core_str_t text);
bool layoutsheet_kit_walk(const uint8_t *data, size_t size, layoutsheet_walked *walked);

#endif
