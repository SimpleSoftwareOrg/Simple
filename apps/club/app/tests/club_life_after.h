#ifndef APPS_CLUB_APP_TESTS_CLUB_LIFE_AFTER_H
#define APPS_CLUB_APP_TESTS_CLUB_LIFE_AFTER_H

#include <stdbool.h>
#include <stdint.h>

typedef enum club_life_after_state {
    CLUB_LIFE_AFTER_LIVE,
    CLUB_LIFE_AFTER_CORRECTED,
    CLUB_LIFE_AFTER_UNCLEAR,
    CLUB_LIFE_AFTER_DELETING,
    CLUB_LIFE_AFTER_EDIT_LOST,
    CLUB_LIFE_AFTER_DELETE_LOST,
    CLUB_LIFE_AFTER_OVERTAKEN,
    CLUB_LIFE_AFTER_RENAMED
} club_life_after_state;

typedef enum club_life_after_act {
    CLUB_LIFE_AFTER_MOVED,
    CLUB_LIFE_AFTER_CANCELLED,
    CLUB_LIFE_AFTER_EDIT,
    CLUB_LIFE_AFTER_WITHDRAW,
    CLUB_LIFE_AFTER_LOOK,
    CLUB_LIFE_AFTER_RESTART,
    CLUB_LIFE_AFTER_MOVED_WITHDRAWN
} club_life_after_act;

typedef enum club_life_after_fault {
    CLUB_LIFE_AFTER_NOT_REACHED = 1,
    CLUB_LIFE_AFTER_NOT_ACTED = 2,
    CLUB_LIFE_AFTER_OTHER_ALERT = 4,
    CLUB_LIFE_AFTER_UNKNOWN_MESSAGE = 8,
    CLUB_LIFE_AFTER_TEXT_LOST = 16,
    CLUB_LIFE_AFTER_ADVICE_FAILS = 32,
    CLUB_LIFE_AFTER_WRONG_COUNT = 64,
    CLUB_LIFE_AFTER_TWIN_TOUCHED = 128,
    CLUB_LIFE_AFTER_NOT_TOLD = 256
} club_life_after_fault;

typedef struct club_life_after_case {
    club_life_after_state state;
    club_life_after_act act;
    uint32_t online;
    const char *alerts[4];
    uint8_t channel;
} club_life_after_case;

__attribute__((warn_unused_result)) uint32_t club_life_after_run(const club_life_after_case *story, bool last_first);

#endif
