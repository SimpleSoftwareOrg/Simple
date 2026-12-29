#ifndef APPS_CLUB_FACE_TESTS_FACE_MONEY_STAGE_H
#define APPS_CLUB_FACE_TESTS_FACE_MONEY_STAGE_H

#include <stddef.h>
#include <stdint.h>

#include "systems/money/money/view_money/tests/view_money_sheet_kit.h"

void face_money_stage_begin(void);
void face_money_stage_longest(void);
void face_money_stage_night(uint8_t source, int64_t bar_cents, uint32_t lines, bool taken);
__attribute__((warn_unused_result)) uint32_t face_money_stage_asked(void);
__attribute__((warn_unused_result)) const void *face_money_stage_state(void *context, const char *name, size_t bytes);

#endif
