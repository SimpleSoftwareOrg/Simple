#ifndef LIB_VIEW_MAY_SRC_MAY_INTERNAL_H
#define LIB_VIEW_MAY_SRC_MAY_INTERNAL_H

#include "lib/view/may/may.h"

__attribute__((warn_unused_result)) const may_need *may_need_at(const may_needs *needs, size_t position);
__attribute__((warn_unused_result)) bool may_term_empty(const may_term *term);
__attribute__((warn_unused_result)) const char *may_term_fault(const may_areas *areas, const may_term *term);
__attribute__((warn_unused_result)) const char *may_need_fault(const may_areas *areas, const may_need *need);
__attribute__((warn_unused_result)) bool may_viewer_named(const may_needs *needs, core_str_t action);
__attribute__((warn_unused_result)) bool may_person_fits(const may_areas *areas, const may_person *person);
__attribute__((warn_unused_result)) bool may_person_listed(const may_areas *areas, const may_person *person);
__attribute__((warn_unused_result)) bool may_person_has(const may_areas *areas, const may_asking *asking, uint16_t area, uint8_t level);

#endif
