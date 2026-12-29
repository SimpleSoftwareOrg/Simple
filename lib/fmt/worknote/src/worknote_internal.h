#ifndef LIB_FMT_WORKNOTE_SRC_WORKNOTE_INTERNAL_H
#define LIB_FMT_WORKNOTE_SRC_WORKNOTE_INTERNAL_H

#include "lib/fmt/worknote/worknote.h"

__attribute__((warn_unused_result)) worknote_fault worknote_text_fault(core_str_t text);
__attribute__((warn_unused_result)) bool worknote_source_valid(core_str_t source);
__attribute__((warn_unused_result)) bool worknote_place_of(core_str_t number, uint32_t *place);

#endif
