#ifndef APPS_CLUB_APP_TESTS_CLUB_LIFE_PLAY_H
#define APPS_CLUB_APP_TESTS_CLUB_LIFE_PLAY_H

enum { CLUB_LIFE_STEPS = 16 };

typedef enum club_life_step {
    THE_END = 0,
    AN_UPDATE,
    QUIET_HOUR,
    QUIET_DAY,
    QUIET_25_DAYS,
    POST_NOW,
    POST_IN_AN_HOUR,
    WITHDRAW_THE_POST,
    NEW_EVENT,
    NEW_EVENT_STAMPED_300_DAYS_AHEAD,
    NEW_EVENT_WITH_A_PICTURE,
    POST_THE_EVENT,
    CANCEL_THE_EVENT,
    KEY_GONE,
    KEY_BACK,
    SIDE_SAYS_401,
    SIDE_SAYS_403,
    SIDE_SAYS_503,
    SIDE_LOSES_ANSWERS,
    SIDE_WELL,
    NEW_DESTINATION,
    ROUTE_OFF,
    NEW_PICTURE_BASE,
    NEW_ZONE,
    SWITCH_OFF,
    SWITCH_ON,
    RESTART,
    CRASH,
    SERVER_DOWN_HALF_AN_HOUR,
    SERVER_DOWN_3_HOURS,
    CLOCK_300_DAYS_AHEAD,
    CLOCK_AN_HOUR_BACK,
    CLOCK_UNKNOWN,
    CLOCK_RIGHT
} club_life_step;

typedef struct club_life_row {
    club_life_step steps[CLUB_LIFE_STEPS];
} club_life_row;

__attribute__((warn_unused_result)) const char *club_life_play(const club_life_row *row);

#endif
