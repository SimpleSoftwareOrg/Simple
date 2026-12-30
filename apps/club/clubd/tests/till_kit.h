#ifndef APPS_CLUB_CLUBD_TESTS_TILL_KIT_H
#define APPS_CLUB_CLUBD_TESTS_TILL_KIT_H

#include <stdbool.h>

#include "apps/club/clubd/tests/page_kit.h"

extern const char till_kit_lines[];
extern const char *till_kit_refuses;

__attribute__((warn_unused_result)) bool till_kit_club(const char *more);

#endif
