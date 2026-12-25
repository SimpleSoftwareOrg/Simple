#ifndef LIB_VIEW_ROWSPANEL_TESTS_ROWSPANEL_KIT_H
#define LIB_VIEW_ROWSPANEL_TESTS_ROWSPANEL_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/view/rowspanel/rowspanel.h"

enum { ROWSPANEL_KIT_ROWS = 200, ROWSPANEL_KIT_BYTES = 262144 };

rowspanel_list *rowspanel_kit_begin(void);
rowspanel_row *rowspanel_kit_row(uint32_t index);
void rowspanel_kit_table(const panels_row *rows, uint32_t count, const void *context);
a2ui_view_rc_t rowspanel_kit_show(const char *layout);
const char *rowspanel_kit_sent(void);
const char *rowspanel_kit_prop(const char *label, const char *key);
const char *rowspanel_kit_data(const char *path);
const char *rowspanel_kit_keys(void);
uint32_t rowspanel_kit_components(const char *start);
uint32_t rowspanel_kit_drawn(void);

#endif
