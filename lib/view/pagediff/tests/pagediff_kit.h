#ifndef LIB_VIEW_PAGEDIFF_TESTS_PAGEDIFF_KIT_H
#define LIB_VIEW_PAGEDIFF_TESTS_PAGEDIFF_KIT_H

#include <stdint.h>

#include "lib/view/pagediff/pagediff.h"

extern const char pagediff_kit_parts[];
extern const char pagediff_kit_data[];

__attribute__((warn_unused_result)) core_str_t pagediff_kit_page(uint32_t place, const char *parts, const char *data);
__attribute__((warn_unused_result)) const char *pagediff_kit_said(core_str_t agreed, core_str_t finished);
__attribute__((warn_unused_result)) const char *pagediff_kit_changed(const char *old, const char *with);
void pagediff_kit_loose(const char *name);
void pagediff_kit_weights(uint32_t weights);
__attribute__((warn_unused_result)) const pagediff_answer *pagediff_kit_answer(void);

#endif
