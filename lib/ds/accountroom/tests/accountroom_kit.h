#ifndef LIB_DS_ACCOUNTROOM_TESTS_ACCOUNTROOM_KIT_H
#define LIB_DS_ACCOUNTROOM_TESTS_ACCOUNTROOM_KIT_H

#include <stdint.h>

#include "lib/ds/accountroom/accountroom.h"

enum { ACCOUNTROOM_KIT_HOUR = 60, ACCOUNTROOM_KIT_FIVE = 300, ACCOUNTROOM_KIT_WEEK = 10080 };

int64_t accountroom_kit_at(int64_t minutes);
accountroom_account *accountroom_kit_account(void);
void accountroom_kit_empty(void);
accountroom_window *accountroom_kit_add(uint32_t left_ppm, uint64_t hour_ppm, uint32_t reset_minutes, uint32_t length_minutes);
accountroom_question accountroom_kit_run(uint32_t minutes);
accountroom_answer accountroom_kit_ask(uint32_t minutes);

#endif
