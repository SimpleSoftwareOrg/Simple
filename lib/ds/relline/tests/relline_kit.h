#ifndef LIB_DS_RELLINE_TESTS_RELLINE_KIT_H
#define LIB_DS_RELLINE_TESTS_RELLINE_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/relline/relline.h"

enum { RELLINE_KIT_ROWS = 12 };

void relline_kit_rows(relline_landed *rows);
__attribute__((warn_unused_result)) relline_order relline_kit_order(const relline_landed *rows, uint32_t from, uint32_t version, uint32_t repair);
__attribute__((warn_unused_result)) bool relline_kit_same(const relline_change *rows, uint32_t count, const uint32_t *numbers);
__attribute__((warn_unused_result)) bool relline_kit_story(relline *line, const relline_landed *rows);

#endif
