#ifndef TOOLS_LANDMOVE_LANDMOVE_H
#define TOOLS_LANDMOVE_LANDMOVE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/ds/guardfiles/guardfiles.h"
#include "lib/ds/landproof/landproof.h"
#include "lib/fmt/landmark/landmark.h"
#include "lib/fmt/landorder/landorder.h"
#include "tools/landfit/landfit.h"

enum {
    LANDMOVE_GIT_LEAST = 2045,
    LANDMOVE_VERSION_PART = 1000,
    LANDMOVE_STEPS = LANDORDER_CHANGES,
    LANDMOVE_LANDINGS_READ = 64,
    LANDMOVE_LIST_PATH_BYTES = 255,
    LANDMOVE_DIGEST_HEX = 64,
    LANDMOVE_WHY_ROOM = LANDORDER_WHY_BYTES + 1
};

typedef enum landmove_wont {
    LANDMOVE_WONT_ORDER_TEXT = 0,
    LANDMOVE_WONT_ELSEWHERE,
    LANDMOVE_WONT_NO_PROOF,
    LANDMOVE_WONT_CLEARED_REDS,
    LANDMOVE_WONT_NOT_WHAT_WAS_READ,
    LANDMOVE_WONT_YES_MISSING,
    LANDMOVE_WONT_NOT_THAT_UNDOING,
    LANDMOVE_WONT_COMMIT_LINES,
    LANDMOVE_WONT_JUDGE_ALONE
} landmove_wont;

typedef struct landmove_git_ops {
    const landfit_git_ops *objects;
    landfit_git_status (*version)(void *context, uint32_t *version);
    landfit_git_status (*place_of)(void *context, gitrun_id *place);
    landfit_git_status (*is_before)(void *context, const gitrun_id *older, const gitrun_id *newer, bool *before);
    landfit_git_status (*newest)(void *context, const gitrun_id *place, uint32_t *landing);
    landfit_git_status (*diff_rows)(void *context, const gitrun_id *from, const gitrun_id *into, core_str_t *rows);
    landfit_git_status (*file_at)(void *context, const gitrun_id *tree, const char *path, core_str_t *bytes);
    landfit_git_status (*move)(void *context, const gitrun_id *from, const gitrun_id *into);
} landmove_git_ops;

typedef struct landmove_row {
    gitrun_id before;
    gitrun_id after;
    core_str_t path;
    bool before_there;
    bool after_there;
    bool before_plain;
    bool after_plain;
} landmove_row;

typedef struct landmove_step {
    gitrun_id commit;
    gitrun_id tree;
    gitrun_id parent;
    gitrun_id agreed;
    landorder_number change;
    uint32_t readers;
    bool owner;
} landmove_step;

typedef struct landmove_room {
    landorder order;
    landorder answer;
    landquestion question;
    buildask_order build;
    buildask_answer built;
    buildask_answer struck;
    landproof proof;
    landmark_mark mark;
    landmove_step steps[LANDMOVE_STEPS];
    uint32_t step_count;
    gitrun_id old_id;
    gitrun_id new_id;
    gitrun_id old_tree;
    gitrun_id new_tree;
    gitrun_id place;
    bool place_known;
    const char *list_path;
    guardfiles_file list;
    guardfiles_space space;
    char question_hex[LANDMOVE_DIGEST_HEX + 1];
    char order_hex[LANDMOVE_DIGEST_HEX + 1];
    char why[LANDMOVE_WHY_ROOM];
    char offered[LANDMARK_MESSAGE_BYTES + 1];
    char message[LANDMARK_MESSAGE_BYTES + 1];
    char list_store[GUARDFILES_FILE_BYTES];
    char before_store[GUARDFILES_FILE_BYTES];
    char after_store[GUARDFILES_FILE_BYTES];
} landmove_room;

bool landmove_read(landmove_room *room, core_str_t text);
bool landmove_run(landmove_room *room, const landmove_git_ops *ops, void *context);

bool landmove_parse_version(core_str_t text, uint32_t *version);
bool landmove_parse_row(core_str_t *rows, landmove_row *row);
bool landmove_parse_newest(core_str_t text, landmark_mark *room, uint32_t *landing);

const landmove_git_ops *landmove_git_table(void);

#endif
