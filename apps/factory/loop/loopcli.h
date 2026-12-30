#ifndef APPS_FACTORY_LOOP_LOOPCLI_H
#define APPS_FACTORY_LOOP_LOOPCLI_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/factory/loop/work/loopwork.h"

typedef enum loopcli_end { LOOPCLI_DONE = 0, LOOPCLI_WRONG, LOOPCLI_USAGE, LOOPCLI_LOCKED, LOOPCLI_LATE } loopcli_end;

typedef struct loopcli {
    loopwork *work;
    const loopworld *world;
    bool (*lock)(void *context);
    void *context;
} loopcli;

typedef struct loopcli_words {
    const char *const *word;
    uint32_t count;
} loopcli_words;

__attribute__((warn_unused_result)) loopcli_end loopcli_usage(const loopworld *world);
__attribute__((warn_unused_result)) loopcli_end loopcli_trouble(const loopcli *cli, const char *words);
__attribute__((warn_unused_result)) loopcli_end loopcli_run(const loopcli *cli, const char *what, const loopcli_words *more);

#endif
