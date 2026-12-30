#ifndef LIB_VIEW_LAYOUTSHEET_LAYOUTSHEET_H
#define LIB_VIEW_LAYOUTSHEET_LAYOUTSHEET_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/view/layout/layout.h"

enum {
    LAYOUTSHEET_SETTINGS_MAX = 16,
    LAYOUTSHEET_VALUE_MAX = 48,
    LAYOUTSHEET_GONE_MAX = LAYOUT_PANELS_MAX + LAYOUTSHEET_SETTINGS_MAX,
    LAYOUTSHEET_TEXT_ROOM = LAYOUT_TEXT_MAX + 4
};

typedef enum {
    LAYOUTSHEET_OK = 0,
    LAYOUTSHEET_NO_LAYOUT,
    LAYOUTSHEET_TWO_LAYOUTS,
    LAYOUTSHEET_LATE_LAYOUT,
    LAYOUTSHEET_LAYOUT,
    LAYOUTSHEET_LONG_LAYOUT,
    LAYOUTSHEET_LONG_LINE,
    LAYOUTSHEET_LONG_SHEET,
    LAYOUTSHEET_FORM,
    LAYOUTSHEET_ORDER,
    LAYOUTSHEET_TWICE,
    LAYOUTSHEET_SETTINGS,
    LAYOUTSHEET_NOTHING_LEFT,
    LAYOUTSHEET_NO_PANEL,
    LAYOUTSHEET_NO_NAME,
    LAYOUTSHEET_NO_VALUE,
    LAYOUTSHEET_NO_ROOM,
    LAYOUTSHEET_NO_SETTING
} layoutsheet_reason;

typedef struct layoutsheet_fault {
    layoutsheet_reason reason;
    layout_rc layout;
    size_t over;
} layoutsheet_fault;

typedef struct layoutsheet_choice {
    const char *name;
    const char *words;
    uint32_t digits;
    uint8_t reserved[4];
} layoutsheet_choice;

typedef struct layoutsheet_panel {
    const char *name;
    const layoutsheet_choice *choices;
    uint32_t choice_count;
    uint8_t reserved[4];
} layoutsheet_panel;

typedef struct layoutsheet_rules {
    const layoutsheet_panel *panels;
    uint32_t panel_count;
    uint32_t layout_line_max;
    uint32_t line_max;
    uint32_t sheet_max;
} layoutsheet_rules;

typedef struct layoutsheet_setting {
    core_str_t panel;
    core_str_t name;
    core_str_t value;
    bool known;
    uint8_t reserved[7];
} layoutsheet_setting;

typedef struct layoutsheet {
    layout tree;
    layout spare;
    layoutsheet_setting settings[LAYOUTSHEET_SETTINGS_MAX];
    core_str_t others;
    uint32_t setting_count;
    uint32_t gone_count;
    char gone[LAYOUTSHEET_GONE_MAX][LAYOUT_NAME_MAX + 1];
    char text[LAYOUTSHEET_TEXT_ROOM];
    uint8_t reserved[4];
} layoutsheet;

_Static_assert(sizeof(layoutsheet) == 3472, "a sheet that was read is 3,472 bytes");

typedef struct layoutsheet_wish {
    core_str_t sheet;
    core_str_t line;
} layoutsheet_wish;

__attribute__((warn_unused_result)) layoutsheet_fault layoutsheet_read(layoutsheet *sheet, const layoutsheet_rules *rules, core_str_t text);
__attribute__((warn_unused_result)) layoutsheet_fault layoutsheet_write(layoutsheet *sheet, const layoutsheet_rules *rules, core_buf_t *text);
__attribute__((warn_unused_result)) layoutsheet_fault layoutsheet_change(layoutsheet *sheet, const layoutsheet_rules *rules, const layoutsheet_wish *wish,
                                                                         core_buf_t *after);
__attribute__((warn_unused_result)) const layoutsheet_setting *layoutsheet_closed(const layoutsheet *sheet);

#endif
