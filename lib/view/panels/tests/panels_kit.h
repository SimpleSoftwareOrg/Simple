#ifndef LIB_VIEW_PANELS_TESTS_PANELS_KIT_H
#define LIB_VIEW_PANELS_TESTS_PANELS_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/view/panels/panels.h"

enum { KIT_OUT_BYTES = 262144, KIT_SIGNS_MAX = 70000 };

typedef struct kit_size {
    uint32_t components;
    uint32_t drawn;
    uint32_t signs;
    uint32_t values;
    uint32_t value_signs;
} kit_size;

void panels_kit_begin(void);
__attribute__((warn_unused_result)) panels_row *panels_kit_row(const char *name);
__attribute__((warn_unused_result)) kit_size *kit_size_of(const char *name);
__attribute__((warn_unused_result)) bool kit_can_take(const char *change);
void kit_frame(const panels_frame *frame);
void kit_table_ends_before(const char *name);
__attribute__((warn_unused_result)) a2ui_view_rc_t kit_show(const char *layout);
__attribute__((warn_unused_result)) const char *kit_sent(void);
__attribute__((warn_unused_result)) const a2ui_view_surface_t *kit_surface(void);
__attribute__((warn_unused_result)) const panels_known *kit_known(void);
__attribute__((warn_unused_result)) bool kit_has(const char *label);
__attribute__((warn_unused_result)) const char *kit_prop(const char *label, const char *key);
__attribute__((warn_unused_result)) uint32_t panels_kit_count(const char *words);
__attribute__((warn_unused_result)) uint32_t kit_longest_line(void);
__attribute__((warn_unused_result)) bool kit_can_be_sent_anew(void);

#endif
