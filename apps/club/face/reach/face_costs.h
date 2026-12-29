#ifndef APPS_CLUB_FACE_REACH_FACE_COSTS_H
#define APPS_CLUB_FACE_REACH_FACE_COSTS_H

#include <stdbool.h>

#include "systems/money/money/costs/costs.h"

__attribute__((warn_unused_result)) bool face_costs_shown(const costs_state *costs, bool off);
__attribute__((warn_unused_result)) bool face_costs_keeps(const char *page, const char *block, bool shown);
__attribute__((warn_unused_result)) const char *face_costs_title(const char *page, const char *block, const char *title, bool shown);

#endif
