#ifndef APPS_CLUB_APP_TESTS_CLUB_LIFE_SHADOW_H
#define APPS_CLUB_APP_TESTS_CLUB_LIFE_SHADOW_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/club/app/tests/club_life_day.h"

enum { CLUB_LIFE_SHADOW_NOON_S = 7200, CLUB_LIFE_SHADOW_DAYS = 14 };

bool club_life_shadow_first_day(void);
bool club_life_shadow_two_weeks(void);
bool club_life_shadow_past_noon(uint32_t day);
bool club_life_shadow_start_with_keys(void);
bool club_life_shadow_switch_on(void);

#endif
