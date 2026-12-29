#ifndef APPS_CLUB_APP_TESTS_CLUB_LIFE_TWO_H
#define APPS_CLUB_APP_TESTS_CLUB_LIFE_TWO_H

#include <stdbool.h>
#include <stdint.h>

enum { CLUB_LIFE_TWO_PEOPLE = 2, CLUB_LIFE_TWO_ARGUMENTS = 320, CLUB_LIFE_TWO_REPLY = 2048 };

typedef struct club_life_two_side {
    char arguments[CLUB_LIFE_TWO_ARGUMENTS];
    char reply[CLUB_LIFE_TWO_REPLY];
    bool is_good;
} club_life_two_side;

extern club_life_two_side club_life_two[CLUB_LIFE_TWO_PEOPLE];

__attribute__((warn_unused_result)) bool club_life_two_approve(uint32_t side, const char *post);
void club_life_two_ask(uint32_t side, const char *action, const char *post, const char *more);
__attribute__((warn_unused_result)) bool club_life_two_at_once(uint32_t first);
__attribute__((warn_unused_result)) bool club_life_two_says(uint32_t side, const char *words);

#endif
