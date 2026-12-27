#ifndef SYSTEMS_FRONT_SYSTEM_FRONT_PRESS_H
#define SYSTEMS_FRONT_SYSTEM_FRONT_PRESS_H

#include "lib/mod/press/press.h"

enum { FRONT_PRESS_RULES = 4, FRONT_PRESS_BOOK = 256, FRONT_PRESS_OPEN = 64, FRONT_PRESS_BINDS = 3 };

typedef enum front_press_family { FRONT_PRESS_KNOWHOW = 1, FRONT_PRESS_POSTING = 2, FRONT_PRESS_NOTIFICATIONS = 3 } front_press_family;

typedef enum front_press_action {
    FRONT_PRESS_KNOWHOW_READ = 1,
    FRONT_PRESS_POSTING_APPROVE = 1,
    FRONT_PRESS_POSTING_SCHEDULE = 2,
    FRONT_PRESS_NOTIFICATIONS_DONE = 1
} front_press_action;

typedef struct front_press_name {
    uint16_t family;
    uint16_t action;
    const char *deed;
    const char *tool;
} front_press_name;

extern const front_press_name front_press_names[FRONT_PRESS_RULES];
extern const press_state front_press_initial;

#endif
