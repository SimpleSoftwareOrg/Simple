#ifndef LIB_FMT_WORKNOTE_SRC_WORKNOTE_INTERNAL_H
#define LIB_FMT_WORKNOTE_SRC_WORKNOTE_INTERNAL_H

#include "lib/fmt/worknote/worknote.h"

worknote_fault worknote_text_fault(core_str_t text);
bool worknote_source_valid(core_str_t source);
bool worknote_place_of(core_str_t number, uint32_t *place);

#endif
