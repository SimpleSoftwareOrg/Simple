#ifndef APPS_DESK_PAGES_TESTS_DESK_PAGES_PLAN_H
#define APPS_DESK_PAGES_TESTS_DESK_PAGES_PLAN_H

#include "apps/desk/pages/desk_pages.h"

extern const char desk_pages_look_text[];

__attribute__((warn_unused_result)) bool desk_pages_look(desk_pages_plan *out);
__attribute__((warn_unused_result)) work_page_asked desk_pages_question(const desk_pages_plan *loaded, uint8_t screen, uint8_t part);

#endif
