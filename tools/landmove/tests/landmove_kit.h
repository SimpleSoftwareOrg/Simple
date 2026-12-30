#ifndef TOOLS_LANDMOVE_TESTS_LANDMOVE_KIT_H
#define TOOLS_LANDMOVE_TESTS_LANDMOVE_KIT_H

#include "tools/landmove/landmove.h"

enum {
    LANDMOVE_KIT_OLD = 0,
    LANDMOVE_KIT_ONE,
    LANDMOVE_KIT_TWO,
    LANDMOVE_KIT_LATER,
    LANDMOVE_KIT_ASIDE,
    LANDMOVE_KIT_OFFER_ONE,
    LANDMOVE_KIT_OFFER_TWO,
    LANDMOVE_KIT_COMMITS
};

enum { LANDMOVE_KIT_LANDING = 12, LANDMOVE_KIT_NEWEST = 11, LANDMOVE_KIT_PAIRS = 8, LANDMOVE_KIT_ROOM = 2048 };

typedef enum landmove_kit_call {
    LANDMOVE_KIT_NO_CALL = 0,
    LANDMOVE_KIT_VERSION,
    LANDMOVE_KIT_PLACE,
    LANDMOVE_KIT_BEFORE,
    LANDMOVE_KIT_NEWEST_OF,
    LANDMOVE_KIT_ROWS,
    LANDMOVE_KIT_TREE,
    LANDMOVE_KIT_COMMIT,
    LANDMOVE_KIT_BASE,
    LANDMOVE_KIT_JOIN,
    LANDMOVE_KIT_BLOB,
    LANDMOVE_KIT_LIST
} landmove_kit_call;

typedef struct landmove_kit_commit {
    gitrun_id commit;
    gitrun_id tree;
    uint32_t parent;
    uint32_t parent_count;
    bool missing;
    char message[LANDMOVE_KIT_ROOM];
} landmove_kit_commit;

typedef struct landmove_kit {
    landmove_room room;
    landmove_kit_commit commits[LANDMOVE_KIT_COMMITS];
    uint32_t version;
    uint32_t place;
    uint32_t place_after;
    uint32_t newest;
    uint32_t newest_after;
    bool move_says_no;
    bool git_is_locked;
    bool between_others;
    bool half_a_row;
    bool other_tree_after;
    bool conflict;
    uint32_t moves;
    landmove_kit_call fails;
    uint32_t fails_after;
    const char *list;
    const char *path;
    const char *mode_after;
    const char *before;
    const char *after;
    landquestion question;
    buildask_order build;
    buildask_answer built;
    landorder order;
    char rows[LANDMOVE_KIT_ROOM];
    char tree_names[2][64];
    char question_text[LANDQUESTION_TEXT_BYTES];
    char build_text[LANDMOVE_KIT_ROOM];
    char built_text[LANDMOVE_KIT_ROOM];
    char text[LANDORDER_STORE_BYTES];
} landmove_kit;

void landmove_kit_begin(landmove_kit *kit);
void landmove_kit_ask(landmove_kit *kit);
void landmove_kit_seal(landmove_kit *kit);
bool landmove_kit_run(landmove_kit *kit);
void landmove_kit_good(landmove_kit *kit);
bool landmove_kit_says(const landmove_kit *kit, landorder_moved_word result, const char *why);
bool landmove_kit_refuses(landmove_kit *kit, const char *why);
void landmove_kit_agree(landmove_kit *kit, uint32_t offer, landorder_kind_word kind, uint32_t who);
const landmove_git_ops *landmove_kit_ops(void);

#endif
