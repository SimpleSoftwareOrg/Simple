#ifndef SYSTEMS_FRONT_SYSTEM_FRONT_PRESS_H
#define SYSTEMS_FRONT_SYSTEM_FRONT_PRESS_H

#include "lib/mod/press/press.h"
#include "lib/view/pressfields/pressfields.h"

enum { FRONT_PRESS_RULES = 12, FRONT_PRESS_BOOK = 256, FRONT_PRESS_OPEN = 64, FRONT_PRESS_BINDS = 6 };

typedef enum front_press_family {
    FRONT_PRESS_KNOWHOW = 1,
    FRONT_PRESS_POSTING = 2,
    FRONT_PRESS_NOTIFICATIONS = 3,
    FRONT_PRESS_MONEY = 4,
    FRONT_PRESS_SCREENS = 5,
    FRONT_PRESS_SALES = 6
} front_press_family;

typedef enum front_press_action {
    FRONT_PRESS_KNOWHOW_READ = 1,
    FRONT_PRESS_POSTING_APPROVE = 1,
    FRONT_PRESS_POSTING_SCHEDULE = 2,
    FRONT_PRESS_NOTIFICATIONS_DONE = 1,
    FRONT_PRESS_MONEY_SET_INCOME = 1,
    FRONT_PRESS_MONEY_SET_COST = 2,
    FRONT_PRESS_MONEY_ANSWER_COST_GAP = 3,
    FRONT_PRESS_MONEY_FILL_COSTS = 4,
    FRONT_PRESS_MONEY_SET_TILL_DAY = 5,
    FRONT_PRESS_SCREENS_KEEP = 1,
    FRONT_PRESS_SCREENS_DROP = 2,
    FRONT_PRESS_SALES_SET_FREE = 1
} front_press_action;

typedef enum front_press_opened {
    FRONT_PRESS_CLOSED = 0,
    FRONT_PRESS_AT_ONCE = 1,
    FRONT_PRESS_ASKED = 2,
    FRONT_PRESS_OWN_QUESTION = 3
} front_press_opened;

typedef struct front_press_name {
    uint16_t family;
    uint16_t action;
    const char *deed;
    const char *tool;
    const char *why;
    const pressfields_hint *hints;
    uint32_t hint_count;
    uint8_t opened;
    bool says_why;
    uint8_t reserved[2];
} front_press_name;

extern const front_press_name front_press_names[FRONT_PRESS_RULES];
extern const press_state front_press_initial;

#endif
