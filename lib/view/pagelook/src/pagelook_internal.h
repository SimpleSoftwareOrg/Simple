#ifndef LIB_VIEW_PAGELOOK_SRC_PAGELOOK_INTERNAL_H
#define LIB_VIEW_PAGELOOK_SRC_PAGELOOK_INTERNAL_H

#include "lib/view/pagelook/pagelook.h"

__attribute__((warn_unused_result)) bool pagelook_plan(pagelook *look);
__attribute__((warn_unused_result)) bool pagelook_columns(pagelook *look, uint32_t index, const pagelook_words *words);
__attribute__((warn_unused_result)) uint32_t pagelook_wanted(const screendoc_source *source);
void pagelook_read_next(pagelook *look);
__attribute__((warn_unused_result)) core_str_t pagelook_plain(void *context, uint8_t kind, core_str_t text);

#endif
