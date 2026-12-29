#ifndef APPS_CLUB_CLUBD_TESTS_STORE_KIT_H
#define APPS_CLUB_CLUBD_TESTS_STORE_KIT_H

#include <stdbool.h>

#include "lib/drv/keystore/tests/made_store.h"

enum { STORE_KIT_TEST = 0, STORE_KIT_LIVE = 1, STORE_KIT_STAFF = 2 };

extern made_store store_kit_made;

bool store_kit_club(const char *more);
bool store_kit_settle(void);

#endif
