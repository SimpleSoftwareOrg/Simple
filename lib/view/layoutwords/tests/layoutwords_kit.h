#ifndef LIB_VIEW_LAYOUTWORDS_TESTS_LAYOUTWORDS_KIT_H
#define LIB_VIEW_LAYOUTWORDS_TESTS_LAYOUTWORDS_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/view/layoutwords/layoutwords.h"

enum { LAYOUTWORDS_KIT_ROWS = 7, LAYOUTWORDS_KIT_ROWS_OF_TEXTS = 6, LAYOUTWORDS_KIT_OWNER = 7 };

extern const char layoutwords_kit_layout[];
extern const panels_row layoutwords_kit_rows[LAYOUTWORDS_KIT_ROWS];

layout_rc layoutwords_kit_begin(const char *layout);
void layoutwords_kit_use(const panels_row *rows, uint32_t row_count);
layoutwords_screen *layoutwords_kit_screen(void);
layoutwords_room *layoutwords_kit_room(void);
const layoutwords_result *layoutwords_kit_result(void);
layoutwords_rc layoutwords_kit_ask(const char *lines);
layoutwords_rc layoutwords_kit_ask_from(uint32_t base, const char *lines);
layoutwords_rc layoutwords_kit_ask_line(core_str_t line);
layout_rc layoutwords_kit_press(const char *change);
const char *layoutwords_kit_text(void);
const char *layoutwords_kit_show(void);
const char *layoutwords_kit_answer(void);
const char *layoutwords_kit_note(void);
const char *layoutwords_kit_moved(void);
bool layoutwords_kit_says(const char *text, const char *line);
void layoutwords_kit_remember(void);
bool layoutwords_kit_is_as_remembered(void);

#endif
