#ifndef TOOLS_LANDFIT_SRC_LANDFIT_INTERNAL_H
#define TOOLS_LANDFIT_SRC_LANDFIT_INTERNAL_H

#include "tools/landfit/landfit.h"

typedef struct landfit_env {
    landfit_room *room;
    const landfit_options *options;
    const landfit_git_ops *ops;
    void *context;
} landfit_env;

typedef struct landfit_commit_meta {
    const landorder_change *change;
    const landfit_commit_info *info;
    core_str_t name;
    core_str_t email;
} landfit_commit_meta;

typedef struct landfit_join_try {
    gitrun_id ours;
    gitrun_id theirs;
    gitrun_id base;
    gitrun_joined joined;
} landfit_join_try;

extern const char landfit_zero_id[];
extern const char landfit_zero_digest[];

void landfit_set_why(landfit_room *room, core_str_t text);
void landfit_set_why_cstr(landfit_room *room, const char *text);
void landfit_fill_hex(char *slot, size_t cap, const gitrun_id *value);
void landfit_zero_step_ids(landfit_room *room, uint32_t index);
void landfit_copy_order_hex(landfit_room *room, const char *order_hex);
void landfit_trim_fitted_paths(landfit_room *room);
void landfit_init_fitted(landfit_room *room, const char *order_hex);

bool landfit_run_take_back(landfit_env *env);
bool landfit_run_stack(landfit_env *env);

bool landfit_load_made(landfit_env *env, const gitrun_id *latest_tree);
bool landfit_load_listing(landfit_env *env, const gitrun_id *tree, core_str_t *out_listing);
bool landfit_load_graph(landfit_env *env, core_str_t listing);
bool landfit_step_details(landfit_env *env, const gitrun_id *before_tree, const gitrun_id *after_tree,
                          uint32_t step_index);
bool landfit_fill_commit_fields(landfit_room *room, landfit_commit_meta *meta);
bool landfit_commit_for_step(landfit_env *env, uint32_t step_index, const gitrun_id *tree,
                             const gitrun_id *parent);
typedef struct landfit_conflict_out {
    char *store;
    size_t cap;
    core_str_t *paths;
    uint32_t found;
    uint32_t kept;
    size_t used;
} landfit_conflict_out;

typedef struct landfit_conflict_counts {
    uint32_t found;
    uint32_t kept;
} landfit_conflict_counts;

void landfit_record_conflicts(landfit_room *room, core_str_t raw, uint32_t *found, uint32_t *kept);
void landfit_clear_conflicts(landfit_room *room);
landfit_git_status landfit_resolve_made(landfit_env *env, uint32_t step_index, landfit_join_try *attempt,
                                        const landfit_conflict_counts *counts);
void landfit_folders_of(landfit_folder_set *set, core_str_t paths, const landfit_folder_set *buck_dirs);
bool landfit_can_mark(const landorder_fit *fit);
bool landfit_parse_conflicts(core_str_t raw, landfit_conflict_out *out);

void landfit_git_reset(landfit_git_state *state);
void landfit_git_word(landfit_git_state *state, bool is_env, const char *first, const char *second);
void landfit_git_begin(landfit_git_state *state);
bool landfit_git_exec(landfit_git_state *state, char *output, size_t cap);
bool landfit_parse_id_line(const char *buffer, size_t len, gitrun_id *out_id);
landfit_git_status landfit_op_replace_made(void *context, const gitrun_id *tree, landfit_made_batch *batch,
                                           gitrun_id *out_tree);
landfit_git_status landfit_op_diff_paths(void *context, const gitrun_id *from, const gitrun_id *into,
                                         core_str_t *paths);
bool landfit_temp_name(const landfit_git_state *state, char out[GITRUN_PATH_BYTES + 1], const char *tail);
void landfit_temp_clear(void);
uint32_t landfit_op_run_guard(void *context, const gitrun_id *before, const gitrun_id *after);

#endif
