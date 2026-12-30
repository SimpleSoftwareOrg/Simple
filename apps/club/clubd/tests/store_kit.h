#ifndef APPS_CLUB_CLUBD_TESTS_STORE_KIT_H
#define APPS_CLUB_CLUBD_TESTS_STORE_KIT_H

#include <stdbool.h>

#include "lib/drv/keystore/tests/made_store.h"

enum { STORE_KIT_TEST = 0, STORE_KIT_LIVE = 1, STORE_KIT_STAFF = 2 };

extern made_store store_kit_made;

__attribute__((warn_unused_result)) bool store_kit_club(const char *more);
__attribute__((warn_unused_result)) bool store_kit_settle(void);

#endif
