#ifndef SYSTEMS_OUTSIDE_D1_D1_ROW_SRC_D1_ROW_PART_H
#define SYSTEMS_OUTSIDE_D1_D1_ROW_SRC_D1_ROW_PART_H

#include "systems/outside/d1/d1_row/d1_row.h"

__attribute__((warn_unused_result)) bool d1_row_text_decode(d1_row *row, const jpull_tok_t *tok, size_t field);
__attribute__((warn_unused_result)) bool d1_row_name_decode(d1_row *row, const jpull_tok_t *tok);
__attribute__((warn_unused_result)) bool d1_row_brand_slot(const d1_row_scope *scope, const uint8_t ident[D1_ID_BYTES], uint8_t *slot);
__attribute__((warn_unused_result)) uint8_t d1_row_small(uint64_t count);

#endif
