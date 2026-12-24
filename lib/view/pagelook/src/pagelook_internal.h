#ifndef LIB_VIEW_PAGELOOK_SRC_PAGELOOK_INTERNAL_H
#define LIB_VIEW_PAGELOOK_SRC_PAGELOOK_INTERNAL_H

#include "lib/view/pagelook/pagelook.h"

bool pagelook_plan(pagelook *look);
void pagelook_read_next(pagelook *look);
core_str_t pagelook_plain(void *context, uint8_t kind, core_str_t text);

#endif
