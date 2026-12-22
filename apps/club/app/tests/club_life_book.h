#ifndef APPS_CLUB_APP_TESTS_CLUB_LIFE_BOOK_H
#define APPS_CLUB_APP_TESTS_CLUB_LIFE_BOOK_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/club/app/tests/club_life_kit.h"

typedef enum club_life_mood {
    CLUB_LIFE_ALL_WELL = 0,
    CLUB_LIFE_IN_TROUBLE,
    CLUB_LIFE_HELD_BACK
} club_life_mood;

void club_life_book_open(void);
bool club_life_book_plan(const char *key, const char *post, int64_t due_utc);
bool club_life_book_take_back(const char *key);
bool club_life_book_look(club_life_mood mood);
bool club_life_book_close(void);
bool club_life_stopped(void);

bool club_life_blame(const char *who, const char *complaint);
const char *club_life_fault(void);

#endif
