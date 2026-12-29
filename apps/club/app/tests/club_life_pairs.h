#ifndef APPS_CLUB_APP_TESTS_CLUB_LIFE_PAIRS_H
#define APPS_CLUB_APP_TESTS_CLUB_LIFE_PAIRS_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/club/app/tests/club_life_change.h"

typedef enum club_life_pairs_act {
    CLUB_LIFE_PAIRS_SEND,
    CLUB_LIFE_PAIRS_EDIT,
    CLUB_LIFE_PAIRS_WITHDRAW,
    CLUB_LIFE_PAIRS_MOVE,
    CLUB_LIFE_PAIRS_RENAME,
    CLUB_LIFE_PAIRS_TYPED,
    CLUB_LIFE_PAIRS_REJECTED,
    CLUB_LIFE_PAIRS_ACTS
} club_life_pairs_act;

typedef enum club_life_pairs_gap {
    CLUB_LIFE_PAIRS_AT_ONCE,
    CLUB_LIFE_PAIRS_LOST,
    CLUB_LIFE_PAIRS_LOOK,
    CLUB_LIFE_PAIRS_GAPS
} club_life_pairs_gap;

typedef enum club_life_pairs_clock {
    CLUB_LIFE_PAIRS_BEFORE,
    CLUB_LIFE_PAIRS_ACROSS,
    CLUB_LIFE_PAIRS_AFTER,
    CLUB_LIFE_PAIRS_OVER,
    CLUB_LIFE_PAIRS_CLOCKS
} club_life_pairs_clock;

typedef enum club_life_pairs_fault {
    CLUB_LIFE_PAIRS_NOT_REACHED = 1,
    CLUB_LIFE_PAIRS_NO_LOOK = 2,
    CLUB_LIFE_PAIRS_NOT_ACTED = 4,
    CLUB_LIFE_PAIRS_UNKNOWN_MESSAGE = 8,
    CLUB_LIFE_PAIRS_TEXT_LOST = 16,
    CLUB_LIFE_PAIRS_ADVICE_FAILS = 32,
    CLUB_LIFE_PAIRS_WRONG_COUNT = 64,
    CLUB_LIFE_PAIRS_TWIN_TOUCHED = 128,
    CLUB_LIFE_PAIRS_HAND_TOUCHED = 256,
    CLUB_LIFE_PAIRS_STILL_OPEN = 512,
    CLUB_LIFE_PAIRS_TOO_MANY = 1024,
    CLUB_LIFE_PAIRS_OLD_TIME = 2048,
    CLUB_LIFE_PAIRS_NO_CALL = 4096,
    CLUB_LIFE_PAIRS_OLD_TITLE = 8192
} club_life_pairs_fault;

typedef struct club_life_pairs_case {
    club_life_pairs_act first;
    club_life_pairs_gap gap;
    club_life_pairs_act second;
    club_life_change_answer answer;
    club_life_pairs_clock clock;
    uint8_t channel;
} club_life_pairs_case;

typedef struct club_life_pairs_seen {
    uint32_t faults;
    bool simple_refused;
    bool no_call;
} club_life_pairs_seen;

typedef enum club_life_pairs_answers {
    CLUB_LIFE_PAIRS_WELL = 1,
    CLUB_LIFE_PAIRS_REFUSED = 2,
    CLUB_LIFE_PAIRS_DONE_UNHEARD = 4,
    CLUB_LIFE_PAIRS_NOT_DONE_UNHEARD = 8,
    CLUB_LIFE_PAIRS_BAD = 14,
    CLUB_LIFE_PAIRS_ALL = 15
} club_life_pairs_answers;

typedef struct club_life_pairs_set {
    club_life_pairs_act first;
    club_life_pairs_gap gap;
    club_life_pairs_act second;
    uint32_t answers;
    bool calls_nothing;
} club_life_pairs_set;

__attribute__((warn_unused_result)) bool club_life_pairs_typed(uint8_t channel);
__attribute__((warn_unused_result)) club_life_pairs_seen club_life_pairs_run(const club_life_pairs_case *story);
__attribute__((warn_unused_result)) uint32_t club_life_pairs_play(uint8_t channel, const club_life_pairs_set *set);

#endif
