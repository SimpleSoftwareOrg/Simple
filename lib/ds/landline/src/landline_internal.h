#ifndef LIB_DS_LANDLINE_SRC_LANDLINE_INTERNAL_H
#define LIB_DS_LANDLINE_SRC_LANDLINE_INTERNAL_H

#include <stdint.h>

#include "lib/ds/landline/landline.h"

__attribute__((warn_unused_result)) uint64_t landline_mix(uint64_t digest, uint32_t number);
__attribute__((warn_unused_result)) uint32_t landline_find(const landline *line, uint32_t seat);
void landline_put(landline *line, const landline_change *change, uint32_t first, uint32_t end);
void landline_take(landline *line, uint32_t first, uint32_t count);
void landline_free_held(landline *line);
__attribute__((warn_unused_result)) landline_rc landline_hold(landline *line, const landline_fact *fact);
__attribute__((warn_unused_result)) landline_rc landline_put_first(landline *line, const landline_fact *fact);
__attribute__((warn_unused_result)) uint32_t landline_tried(const landline *line);
__attribute__((warn_unused_result)) landline_rc landline_start_build(landline *line, const landline_fact *fact);
__attribute__((warn_unused_result)) landline_rc landline_end_build(landline *line, const landline_fact *fact);
__attribute__((warn_unused_result)) landline_rc landline_clear_red(landline *line, const landline_fact *fact);

#endif
