#ifndef APPS_FACTORY_LOOP_BOX_LOOPBOX_H
#define APPS_FACTORY_LOOP_BOX_LOOPBOX_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/factory/loop/change/loopworld.h"
#include "apps/factory/loop/issue/loopconf.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum { LOOPBOX_SAID_BYTES = 2000, LOOPBOX_TROUBLE_BYTES = 1024, LOOPBOX_WORDS_BYTES = 4096 };

typedef struct loopbox {
    const loopworld *world;
    const loopconf *conf;
    core_str_t base;
    core_str_t patch;
    int64_t run;
    int64_t swept;
    const char *waits;
    bool base_is_cut;
    loopcommand command;
    loopworld_answer answer;
    core_buf_t words;
    char words_text[LOOPBOX_WORDS_BYTES];
    char line[LOOPBOX_WORDS_BYTES];
    char trouble[LOOPBOX_TROUBLE_BYTES];
    char said[LOOPBOX_SAID_BYTES];
} loopbox;

typedef struct loopbox_space {
    int64_t disk_gb;
    int64_t memory_gb;
    bool stopped;
} loopbox_space;

typedef enum loopbox_next {
    LOOPBOX_STEP_FAILED = 0,
    LOOPBOX_STEP_WAITS,
    LOOPBOX_STEP_NO_ROOM,
    LOOPBOX_STEP_READ,
    LOOPBOX_STEP_SAYS_NO,
    LOOPBOX_STEP_NO_ANSWER,
    LOOPBOX_STEP_CUT,
    LOOPBOX_STEP_ENDED,
    LOOPBOX_STEP_BASE_NOT_GREEN
} loopbox_next;

typedef enum loopbox_swept { LOOPBOX_SWEEP_FAILED = 0, LOOPBOX_SWEEP_STAYS, LOOPBOX_SWEEP_GONE, LOOPBOX_SWEEP_NONE } loopbox_swept;

typedef bool (*loopbox_needed)(const void *context, int64_t run);

bool loopbox_is_on(const loopconf *conf);
void loopbox_open(loopbox *box, const loopworld *world, const loopconf *conf);
loopbox_next loopbox_step(loopbox *box, const loopbox_space *space);
bool loopbox_drop(loopbox *box);
bool loopbox_drop_cut(loopbox *box);
loopbox_swept loopbox_sweep(loopbox *box, loopbox_needed needed, const void *context);
const char *loopbox_why(loopbox_next next);
void loopbox_put_again(const loopbox *box, core_buf_t *into);
void loopbox_put_stays(const loopbox *box, core_buf_t *into);
void loopbox_put_person(const loopbox *box, loopbox_next next, int64_t issue, core_buf_t *into);

#endif
