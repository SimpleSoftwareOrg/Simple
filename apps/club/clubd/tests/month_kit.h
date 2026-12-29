#ifndef APPS_CLUB_CLUBD_TESTS_MONTH_KIT_H
#define APPS_CLUB_CLUBD_TESTS_MONTH_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/view/screenframe/screenframe.h"

enum { MONTH_KIT_KEPT_MOST = SCREENFRAME_ROOM_KEPT };

__attribute__((warn_unused_result)) bool month_kit_call(const char *tool, const char *arguments);
__attribute__((warn_unused_result)) bool month_kit_income(uint32_t day, uint32_t bar);
__attribute__((warn_unused_result)) bool month_kit_line(const char *name, const char *result, uint32_t amount);
__attribute__((warn_unused_result)) bool month_kit_look(const char *month, uint32_t wide);
__attribute__((warn_unused_result)) bool month_kit_full_book(void);
__attribute__((warn_unused_result)) bool month_kit_first_nights(uint32_t nights);
__attribute__((warn_unused_result)) bool month_kit_two_events_a_night(void);
__attribute__((warn_unused_result)) uint32_t month_kit_kept(void);

#endif
