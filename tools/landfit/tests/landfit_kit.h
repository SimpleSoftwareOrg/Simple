#ifndef TOOLS_LANDFIT_TESTS_LANDFIT_KIT_H
#define TOOLS_LANDFIT_TESTS_LANDFIT_KIT_H

#include "tools/landfit/landfit.h"

enum { LANDFIT_KIT_COMMITS = 48, LANDFIT_KIT_FILES = 20, LANDFIT_KIT_CONFLICT_ROOM = 65536, LANDFIT_KIT_MADE = 16 };

extern const char landfit_kit_digest[];

typedef struct landfit_kit_file {
    const char *path;
    const char *value;
} landfit_kit_file;

typedef struct landfit_kit_commit {
    gitrun_id commit;
    gitrun_id tree;
    gitrun_id parent;
    uint32_t parent_count;
    const char *author;
    const char *email;
    const char *message;
    bool present;
    landfit_kit_file files[LANDFIT_KIT_FILES];
    uint32_t file_count;
    const char *diff_override;
    size_t diff_override_len;
} landfit_kit_commit;

typedef struct landfit_kit_made {
    gitrun_id tree;
    gitrun_id parent;
    char person[64];
    char address[64];
    uint64_t seconds;
    char message[1024];
} landfit_kit_made;

typedef struct landfit_kit_fake {
    landfit_kit_commit commits[LANDFIT_KIT_COMMITS];
    uint32_t commit_count;
    const char *listing;
    size_t listing_len;
    const char *made_table;
    uint32_t guard_answer;
    bool replace_ok;
    bool replace_missing;
    const char *conflict_override;
    size_t conflict_override_len;
    gitrun_id made_commit_seq;
    uint32_t commit_counter;
    uint32_t tree_counter;
    char diff_buf[LANDFIT_KIT_CONFLICT_ROOM];
    char conflict_buf[LANDFIT_KIT_CONFLICT_ROOM];
    char buck_texts[8][512];
    gitrun_id buck_ids[8];
    uint32_t buck_count;
    gitrun_id made_blob_id;
    landfit_kit_made made[LANDFIT_KIT_MADE];
    gitrun_id last_theirs;
    gitrun_id last_base;
    uint32_t guard_calls;
} landfit_kit_fake;

void landfit_kit_make_id(uint32_t number, char tag, gitrun_id *out);
void landfit_kit_fake_reset(landfit_kit_fake *fake);
const landfit_git_ops *landfit_kit_fake_ops(void);
void landfit_kit_add_commit(landfit_kit_fake *fake, const landfit_kit_commit *entry);
void landfit_kit_add_buck(landfit_kit_fake *fake, uint32_t number, const char *text);
void landfit_kit_setup_order(landfit_room *room, const gitrun_id *latest, uint32_t changes);
void landfit_kit_set_change(landfit_room *room, uint32_t index, uint32_t number, const gitrun_id *commit);

#endif
