#ifndef APPS_CLUB_APP_TESTS_CLUB_LIFE_DAY_H
#define APPS_CLUB_APP_TESTS_CLUB_LIFE_DAY_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/club/app/tests/club_life_kit.h"

enum {
    CLUB_LIFE_DAY_CHANNEL = 3,
    CLUB_LIFE_DAY_NIGHTS = 23,
    CLUB_LIFE_DAY_LATE = 24,
    CLUB_LIFE_DAY_FAR = 25,
    CLUB_LIFE_DAY_POSTER_ONLY = 5,
    CLUB_LIFE_DAY_NO_PICTURE = 7,
    CLUB_LIFE_DAY_CALLS = 10
};

bool club_life_day_settings(void);
bool club_life_day_step_three(void);
void club_life_day_event(uint32_t number);
void club_life_day_move(uint32_t number);
bool club_life_day_sync(void);
bool club_life_day_one(void);
int64_t club_life_day_start_of(uint32_t number);
bool club_life_day_post(uint32_t number, char post[CLUB_LIFE_POST_CHARS]);
bool club_life_day_reads(uint32_t number, const char *state);
bool club_life_day_approve(uint32_t number);
bool club_life_day_show(uint32_t number);

#endif
