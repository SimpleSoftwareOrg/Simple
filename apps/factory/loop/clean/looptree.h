#ifndef APPS_FACTORY_LOOP_CLEAN_LOOPTREE_H
#define APPS_FACTORY_LOOP_CLEAN_LOOPTREE_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/factory/loop/change/loopworld.h"

enum { LOOPTREE_DEEP = 64, LOOPTREE_BATCH = 4096, LOOPTREE_PATH_BYTES = 4096, LOOPTREE_NAME_BYTES = 32 };

typedef struct looptree_level {
    int32_t folder;
    int32_t above;
    const char *name;
    uint32_t place;
    uint32_t length;
    unsigned char text[LOOPTREE_BATCH];
} looptree_level;

typedef struct looptree {
    const loopworld_output *output;
    uint64_t bytes;
    uint32_t deep;
    uint64_t lifted;
    bool again;
    char runs[LOOPTREE_PATH_BYTES];
    char run[LOOPTREE_NAME_BYTES];
    looptree_level level[LOOPTREE_DEEP];
} looptree;

__attribute__((warn_unused_result)) loopworld_tree looptree_look(looptree *tree, const loopworld_output *output);
__attribute__((warn_unused_result)) loopworld_tree looptree_clear(looptree *tree, const loopworld_output *output, uint64_t *bytes);
__attribute__((warn_unused_result)) bool looptree_opened(core_str_t folder);

#endif
