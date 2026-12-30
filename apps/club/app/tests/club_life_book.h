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
__attribute__((warn_unused_result)) bool club_life_book_plan(const char *key, const char *post, int64_t due_utc);
__attribute__((warn_unused_result)) bool club_life_book_take_back(const char *key);
void club_life_book_may_refuse(void);
void club_life_book_hold(void);
__attribute__((warn_unused_result)) bool club_life_book_unsent(uint32_t number, const char **key, const char **post);
__attribute__((warn_unused_result)) bool club_life_book_left_with(uint32_t number, const char *words);
__attribute__((warn_unused_result)) bool club_life_book_plan_again(uint32_t number, int64_t due_utc);
__attribute__((warn_unused_result)) bool club_life_book_look(club_life_mood mood);
__attribute__((warn_unused_result)) bool club_life_book_close(void);
__attribute__((warn_unused_result)) bool club_life_stopped(void);

__attribute__((warn_unused_result)) bool club_life_blame(const char *who, const char *complaint);
__attribute__((warn_unused_result)) const char *club_life_fault(void);

#endif
