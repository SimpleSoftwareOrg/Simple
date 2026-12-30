#ifndef TOOLS_LANDMOVE_SRC_LANDMOVE_INTERNAL_H
#define TOOLS_LANDMOVE_SRC_LANDMOVE_INTERNAL_H

#include "tools/landmove/landmove.h"

typedef struct landmove_env {
    landmove_room *room;
    const landmove_git_ops *ops;
    void *context;
} landmove_env;

bool landmove_end(landmove_room *room, landorder_moved_word result, const char *why);
bool landmove_no(landmove_room *room, landmove_wont wont, const char *text);
bool landmove_no_commit(landmove_room *room, const gitrun_id *commit, const char *text);
bool landmove_no_change(landmove_room *room, landmove_wont wont, landorder_number change, const char *text);
bool landmove_same_id(const gitrun_id *left, const gitrun_id *right);
void landmove_hex(char out[LANDMOVE_DIGEST_HEX + 1], const uint8_t *digest);

bool landmove_prove(landmove_env *env);
bool landmove_walk(landmove_env *env);
bool landmove_join_again(landmove_env *env);
bool landmove_agreed(landmove_env *env);
bool landmove_guarded(landmove_env *env);

#endif
