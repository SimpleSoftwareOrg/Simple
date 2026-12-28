#ifndef APPS_CLUB_FACE_REACH_FACE_COSTS_H
#define APPS_CLUB_FACE_REACH_FACE_COSTS_H

#include <stdbool.h>

#include "systems/money/money/costs/costs.h"

bool face_costs_shown(const costs_state *costs, bool off);
bool face_costs_keeps(const char *page, const char *block, bool shown);
const char *face_costs_title(const char *page, const char *block, const char *title, bool shown);

#endif
