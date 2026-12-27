#ifndef APPS_FACTORY_LOOP_BOX_LOOPBOX_H
#define APPS_FACTORY_LOOP_BOX_LOOPBOX_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/factory/loop/change/loopworld.h"
#include "apps/factory/loop/issue/loopconf.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum { LOOPBOX_SAID_BYTES = 2000, LOOPBOX_TROUBLE_BYTES = 1024, LOOPBOX_WORDS_BYTES = 4096 };

typedef enum loopbox_state { LOOPBOX_NONE = 0, LOOPBOX_WORKS, LOOPBOX_GREEN, LOOPBOX_RED, LOOPBOX_BROKEN } loopbox_state;

typedef enum loopbox_which { LOOPBOX_PATCH = 0, LOOPBOX_BASE } loopbox_which;

typedef struct loopbox {
    const loopworld *world;
    const loopconf *conf;
    core_str_t base;
    int64_t run;
    loopcommand command;
    loopworld_answer answer;
    core_buf_t words;
    char words_text[LOOPBOX_WORDS_BYTES];
    char line[LOOPBOX_WORDS_BYTES];
    char trouble[LOOPBOX_TROUBLE_BYTES];
    char said[LOOPBOX_SAID_BYTES];
} loopbox;

bool loopbox_is_on(const loopconf *conf);
void loopbox_open(loopbox *box, const loopworld *world, const loopconf *conf);
bool loopbox_base_has_check(loopbox *box, bool *has);
bool loopbox_start(loopbox *box, loopbox_which which);
bool loopbox_look(loopbox *box, loopbox_which which, loopbox_state *state);
core_str_t loopbox_last_line(core_str_t said);
bool loopbox_drop(loopbox *box);

#endif
