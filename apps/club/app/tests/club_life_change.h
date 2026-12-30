#ifndef APPS_CLUB_APP_TESTS_CLUB_LIFE_CHANGE_H
#define APPS_CLUB_APP_TESTS_CLUB_LIFE_CHANGE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/https/https.h"

typedef enum club_life_change_answer {
    CLUB_LIFE_CHANGE_WELL,
    CLUB_LIFE_CHANGE_REFUSED,
    CLUB_LIFE_CHANGE_LOST,
    CLUB_LIFE_CHANGE_SILENT,
    CLUB_LIFE_CHANGE_ANSWERS
} club_life_change_answer;

typedef struct club_life_change_far {
    club_life_change_answer next;
    uint32_t calls;
} club_life_change_far;

extern club_life_change_far club_life_change;

__attribute__((warn_unused_result)) club_life_change_answer club_life_change_take(const https_exchange *call);
__attribute__((warn_unused_result)) https_outcome club_life_change_refuse(const https_exchange *call, https_reply *reply);
__attribute__((warn_unused_result)) https_outcome club_life_change_lose(https_reply *reply);

#endif
