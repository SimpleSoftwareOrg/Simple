#ifndef APPS_FACTORY_LOOP_CLEAN_LOOPCLEAN_H
#define APPS_FACTORY_LOOP_CLEAN_LOOPCLEAN_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/factory/loop/change/loopworld.h"
#include "lib/base/core/arena.h"
#include "lib/base/core/str.h"

enum { LOOPCLEAN_PATH_BYTES = 4096, LOOPCLEAN_NAMES_BYTES = 65536, LOOPCLEAN_SAID_BYTES = 64 };

typedef struct loopclean_asked {
    core_str_t runs;
    core_str_t factory;
    core_str_t docker;
    int64_t run;
} loopclean_asked;

typedef struct loopclean {
    const loopworld *world;
    core_arena_t *arena;
    int64_t clearing;
    uint64_t bytes;
    const char *words;
    loopcommand command;
    loopworld_answer answer;
    char said[LOOPCLEAN_SAID_BYTES];
    char top[LOOPCLEAN_PATH_BYTES];
    char folder[LOOPCLEAN_PATH_BYTES];
    char place[LOOPCLEAN_PATH_BYTES];
    char names[LOOPCLEAN_NAMES_BYTES];
} loopclean;

typedef enum loopclean_end { LOOPCLEAN_LATER = 0, LOOPCLEAN_DONE, LOOPCLEAN_BROKEN, LOOPCLEAN_GOES } loopclean_end;

__attribute__((warn_unused_result)) bool loopclean_below(core_str_t place, core_str_t folder);
__attribute__((warn_unused_result)) bool loopclean_sees(core_str_t place, core_str_t top, core_str_t folder);
__attribute__((warn_unused_result)) bool loopclean_mounted(loopclean *clean, const loopclean_asked *asked);
__attribute__((warn_unused_result)) loopclean_end loopclean_run(loopclean *clean, const loopclean_asked *asked);
void loopclean_leave(loopclean *clean);
__attribute__((warn_unused_result)) uint64_t loopclean_measure(loopclean *clean, core_str_t runs, int64_t run);

#endif
