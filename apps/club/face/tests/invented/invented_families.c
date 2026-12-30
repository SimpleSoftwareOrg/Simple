#include <stddef.h>

#include "apps/club/face/tests/invented/invented.h"
#include "apps/club/face/tests/invented/invented_calendar.h"
#include "apps/club/face/tests/invented/invented_knowhow.h"
#include "apps/club/face/tests/invented/invented_menu.h"
#include "apps/club/face/tests/invented/invented_recipes.h"
#include "apps/club/face/tests/invented/invented_shifts.h"

const invented_family *const invented_families[] = {&invented_family_calendar,
                                                  &invented_family_shifts,
                                                  &invented_family_menu,
                                                  &invented_family_recipes,
                                                  &invented_family_knowhow,
                                                  NULL};
