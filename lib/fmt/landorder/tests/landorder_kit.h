#ifndef LIB_FMT_LANDORDER_TESTS_LANDORDER_KIT_H
#define LIB_FMT_LANDORDER_TESTS_LANDORDER_KIT_H

#include <stdbool.h>

#include "lib/fmt/landorder/landorder.h"

enum { LANDORDER_KIT_FORMS = 8, LANDORDER_KIT_BYTES = 262400 };

typedef struct landorder_kit_text {
    core_buf_t into;
    char bytes[LANDORDER_KIT_BYTES];
} landorder_kit_text;

extern const char *const landorder_kit_texts[LANDORDER_KIT_FORMS];
extern const landorder landorder_kit_samples[LANDORDER_KIT_FORMS];

__attribute__((warn_unused_result)) core_str_t landorder_kit_write(landorder_kit_text *text, const landorder *order);
__attribute__((warn_unused_result)) core_str_t landorder_kit_change(landorder_kit_text *text, landorder_form form, const char *old, const char *fresh);
void landorder_kit_edge(landorder *order, landorder_form form, bool large);

#endif
