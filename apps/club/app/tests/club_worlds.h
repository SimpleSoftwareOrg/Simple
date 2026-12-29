#ifndef APPS_CLUB_APP_TESTS_CLUB_WORLDS_H
#define APPS_CLUB_APP_TESTS_CLUB_WORLDS_H

#include <stdbool.h>
#include <stdint.h>

typedef enum club_world {
    CLUB_WORLD_MONEY = 0,
    CLUB_WORLD_NOTIFY = 1,
    CLUB_WORLD_RICH = 2,
    CLUB_WORLD_VENUE = 3,
    CLUB_WORLD_VIVA = 4,
    CLUB_WORLDS = 5
} club_world;

__attribute__((warn_unused_result)) const char *club_worlds_name(club_world world);
__attribute__((warn_unused_result)) bool club_worlds_replay(club_world world);
__attribute__((warn_unused_result)) const void *club_worlds_state(const char *selector, uint32_t bytes);

#endif
