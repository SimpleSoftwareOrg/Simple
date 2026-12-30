#ifndef SYSTEMS_OUTSIDE_ICASH_ICASH_PARSE_LINES_SRC_ICASH_PARSE_LINES_PART_H
#define SYSTEMS_OUTSIDE_ICASH_ICASH_PARSE_LINES_SRC_ICASH_PARSE_LINES_PART_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/outside/icash/icash_parse_lines/src/icash_parse_lines_glue.h"

__attribute__((warn_unused_result)) uint8_t icash_parse_lines_register(const icash_parse_receipts_tills *tills, uint32_t cash_register);
__attribute__((warn_unused_result)) bool icash_parse_lines_tip(const icash_parse_receipts_tills *tills, const char *inventory);
__attribute__((warn_unused_result)) bool icash_parse_lines_head(const icash_lines_receipt *receipt, const icash_parse_receipts_tills *tills,
                                                                mix_put_receipt_lines *head);
void icash_parse_lines_line(const icash_lines_line *line, const icash_parse_receipts_tills *tills, mix_receipt_line *into);

_Static_assert(ICASH_LINES_MAX == ICASH_PARSE_LINES_PARTS * MIX_LINES_MAX, "the lines of a receipt fill the parts");
_Static_assert(sizeof(mix_put_receipt_lines) == ICASH_PARSE_LINES_HEAD_BYTES, "the head of a lines record");
_Static_assert(sizeof(mix_receipt_line) == ICASH_PARSE_LINES_LINE_BYTES, "one line of a lines record");

#endif
