#ifndef APPS_CLUB_APP_TESTS_CLUB_LIFE_CERTAIN_H
#define APPS_CLUB_APP_TESTS_CLUB_LIFE_CERTAIN_H

#include "apps/club/app/tests/club_life_kit.h"

enum {
    CERTAIN_HAS = CLUB_LIFE_HAS_CALENDAR | CLUB_LIFE_HAS_PICTURES | CLUB_LIFE_HAS_GOOGLE
};

extern const char club_life_certain_show[];

__attribute__((warn_unused_result)) bool club_life_certain_live(void);

#endif
