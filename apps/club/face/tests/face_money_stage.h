#ifndef APPS_CLUB_FACE_TESTS_FACE_MONEY_STAGE_H
#define APPS_CLUB_FACE_TESTS_FACE_MONEY_STAGE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/money/night_sheet/tests/night_sheet_kit.h"

enum { MONEY_STAGE_PAY = 7777 };

bool face_money_stage_begin(uint32_t shifts);
uint32_t face_money_stage_asked(void);
const void *face_money_stage_state(void *context, const char *name, size_t bytes);

#endif
