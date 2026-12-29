#ifndef APPS_FACTORY_LOOP_CHANGE_LOOPCHANGE_H
#define APPS_FACTORY_LOOP_CHANGE_LOOPCHANGE_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/factory/loop/change/loopworld.h"
#include "apps/factory/loop/issue/loopconf.h"

enum { LOOPCHANGE_PATHS_BYTES = 1048576, LOOPCHANGE_WHYS = 5, LOOPCHANGE_WHY_BYTES = 512, LOOPCHANGE_PLACE_BYTES = 4096 };

enum { LOOPCHANGE_ID_BYTES = 72 };

typedef enum loopchange_who { LOOPCHANGE_NOBODY = 0, LOOPCHANGE_READERS, LOOPCHANGE_OWNER, LOOPCHANGE_JUDGE } loopchange_who;

typedef struct loopchange_patch {
    core_str_t base;
    core_str_t bytes;
} loopchange_patch;

typedef struct loopchange {
    const loopworld *world;
    const loopconf *conf;
    loopcommand command;
    loopworld_answer answer;
    loopchange_patch patch;
    loopchange_who who;
    uint32_t whys;
    size_t path_bytes;
    bool listed;
    char tree[LOOPCHANGE_ID_BYTES];
    char why[LOOPCHANGE_WHYS][LOOPCHANGE_WHY_BYTES];
    char top[LOOPCHANGE_PLACE_BYTES];
    char git[LOOPCHANGE_PLACE_BYTES];
    char place[LOOPCHANGE_PLACE_BYTES];
    char trouble[LOOPCHANGE_WHY_BYTES];
    char paths[LOOPCHANGE_PATHS_BYTES];
    char lines[LOOPCHANGE_PATHS_BYTES];
} loopchange;

__attribute__((warn_unused_result)) const char *loopchange_who_name(loopchange_who who);
__attribute__((warn_unused_result)) bool loopchange_look(loopchange *change, const loopchange_patch *patch);

#endif
