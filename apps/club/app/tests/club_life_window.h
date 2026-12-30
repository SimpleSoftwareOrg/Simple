#ifndef APPS_CLUB_APP_TESTS_CLUB_LIFE_WINDOW_H
#define APPS_CLUB_APP_TESTS_CLUB_LIFE_WINDOW_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/club/app/tests/club_life_kit.h"

enum { CLUB_LIFE_WINDOW_LENGTH_MS = 1200000, CLUB_LIFE_WINDOW_ANY = 0 };

extern char club_life_window_pub[CLUB_LIFE_POST_CHARS];

__attribute__((warn_unused_result)) uint32_t club_life_window_call(uint16_t operation);
__attribute__((warn_unused_result)) bool club_life_window_reach(uint16_t operation);

#endif
