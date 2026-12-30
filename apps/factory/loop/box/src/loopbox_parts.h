#ifndef APPS_FACTORY_LOOP_BOX_SRC_LOOPBOX_PARTS_H
#define APPS_FACTORY_LOOP_BOX_SRC_LOOPBOX_PARTS_H

#include "apps/factory/loop/box/loopbox.h"

typedef enum loopbox_state { LOOPBOX_NONE = 0, LOOPBOX_CREATED, LOOPBOX_WORKS, LOOPBOX_GREEN, LOOPBOX_RED, LOOPBOX_BROKEN } loopbox_state;

typedef enum loopbox_which { LOOPBOX_PATCH = 0, LOOPBOX_BASE } loopbox_which;

__attribute__((warn_unused_result)) bool loopbox_base_has_check(loopbox *box, bool *has);
__attribute__((warn_unused_result)) bool loopbox_start(loopbox *box, loopbox_which which);
__attribute__((warn_unused_result)) bool loopbox_look(loopbox *box, loopbox_which which, loopbox_state *state);
__attribute__((warn_unused_result)) bool loopbox_list(loopbox *box, core_str_t *runs);
__attribute__((warn_unused_result)) bool loopbox_drop(loopbox *box);
void loopbox_drop_now(loopbox *box);
__attribute__((warn_unused_result)) core_str_t loopbox_last_line(core_str_t said);
void loopbox_keep_said(loopbox *box, core_str_t said, bool only_red);

#endif
