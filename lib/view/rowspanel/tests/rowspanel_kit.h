#ifndef LIB_VIEW_ROWSPANEL_TESTS_ROWSPANEL_KIT_H
#define LIB_VIEW_ROWSPANEL_TESTS_ROWSPANEL_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/view/rowspanel/rowspanel.h"

enum { ROWSPANEL_KIT_ROWS = 200, ROWSPANEL_KIT_BYTES = 262144 };

__attribute__((warn_unused_result)) rowspanel_list *rowspanel_kit_begin(void);
__attribute__((warn_unused_result)) rowspanel_row *rowspanel_kit_row(uint32_t index);
void rowspanel_kit_table(const panels_row *rows, uint32_t count, const void *context);
__attribute__((warn_unused_result)) a2ui_view_rc_t rowspanel_kit_show(const char *layout);
__attribute__((warn_unused_result)) const char *rowspanel_kit_sent(void);
__attribute__((warn_unused_result)) const char *rowspanel_kit_prop(const char *label, const char *key);
__attribute__((warn_unused_result)) const char *rowspanel_kit_data(const char *path);
__attribute__((warn_unused_result)) const char *rowspanel_kit_keys(void);
__attribute__((warn_unused_result)) uint32_t rowspanel_kit_components(const char *start);
__attribute__((warn_unused_result)) uint32_t rowspanel_kit_drawn(void);

#endif
