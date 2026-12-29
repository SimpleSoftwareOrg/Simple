#ifndef APPS_CLUB_FACE_TESTS_FACE_DAY_STAGE_H
#define APPS_CLUB_FACE_TESTS_FACE_DAY_STAGE_H

#include "lib/base/core/str.h"
#include "systems/house/knowhow/knowhow_keep/knowhow_keep.h"
#include "systems/money/pos/items/items.h"
#include "systems/trade/recipes/recipes_keep/recipes_keep.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"
#include "systems/venue/shared/venue_calendar_content/venue_calendar_content.h"
#include "systems/venue/shared/venue_people/venue_people.h"
#include "systems/venue/staff/shifts/shifts.h"

enum { STAGE_ANNA = 1, STAGE_BORIS = 2, STAGE_BAR = 1, STAGE_DOOR = 2, STAGE_HOUR = 3600, STAGE_PAY = 90125 };
enum { STAGE_YESTERDAY, STAGE_TODAY, STAGE_TOMORROW, STAGE_TOMORROW_LATE, STAGE_IN_A_WEEK, STAGE_EVENTS };

typedef struct face_day_texts {
    const char *line_up;
    const char *about;
    const char *dress;
    const char *ticket;
} face_day_texts;

typedef struct face_day_stage {
    venue_calendar_calendar calendar;
    venue_calendar_content content;
    venue_people_people people;
    shifts_roster roster;
    const items_menu *menu;
    const recipes_book *recipes;
    const house_roles_book *roles;
    const knowhow_book *articles;
    const knowhow_text *article_text;
    const knowhow_receipts *receipts;
    const char *without;
    const char *short_by_one;
    uint32_t strange;
} face_day_stage;

extern const face_day_texts face_day_stage_plain;

__attribute__((warn_unused_result)) face_day_stage *face_day_stage_begin(void);
__attribute__((warn_unused_result)) int64_t face_day_stage_utc(const char *day, int32_t hour);
void face_day_stage_remove(uint32_t event);
void face_day_stage_forget_night(uint32_t event);
void face_day_stage_start(uint32_t event);
void face_day_stage_move(uint32_t event, const char *day, int32_t from_hour, int32_t hours);
void face_day_stage_work_until(uint32_t event, int16_t minutes);
void face_day_stage_cancel(uint32_t event);
void face_day_stage_sell_out(uint32_t event);
void face_day_stage_texts(uint32_t event, const face_day_texts *texts);
void face_day_stage_nights(uint32_t count);
void face_day_stage_call(uint32_t event, core_str_t title);
void face_day_stage_position(uint8_t number, core_str_t name);
__attribute__((warn_unused_result)) const void *face_day_stage_state(void *context, const char *name, size_t bytes);

#endif
