#ifndef SYSTEMS_POSTING_EDITORIAL_YES_SHEET_YES_SHEET_H
#define SYSTEMS_POSTING_EDITORIAL_YES_SHEET_YES_SHEET_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/view/rows/rows.h"
#include "systems/posting/editorial/yes_rows/yes_rows.h"

extern const rows_table yes_sheet_table;

__attribute__((warn_unused_result)) bool yes_sheet_collect(const yes_rows_ask *ask, unsigned char *place, uint32_t capacity, uint32_t *bytes);
__attribute__((warn_unused_result)) bool yes_sheet_parse_id(core_str_t text, uint8_t out[EDITORIAL_ID_BYTES]);

#endif
