#ifndef APPS_CLUB_APP_TESTS_CLUB_LIFE_CLOCK_H
#define APPS_CLUB_APP_TESTS_CLUB_LIFE_CLOCK_H

#include <stdbool.h>
#include <stdint.h>

__attribute__((warn_unused_result)) bool club_life_clock_plan_at(const char *post, const char *local);
__attribute__((warn_unused_result)) bool club_life_clock_says(const char *words);
__attribute__((warn_unused_result)) bool club_life_clock_google_has(uint8_t channel, const char *words);
__attribute__((warn_unused_result)) int64_t club_life_clock_left_utc(uint8_t channel);

#endif
