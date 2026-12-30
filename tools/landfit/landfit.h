#ifndef TOOLS_LANDFIT_LANDFIT_H
#define TOOLS_LANDFIT_LANDFIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/buckread/buckread.h"
#include "lib/fmt/landmark/landmark.h"
#include "lib/fmt/landorder/landorder.h"
#include "lib/fmt/madefiles/madefiles.h"
#include "lib/io/gitrun/gitrun.h"

enum {
    LANDFIT_PACKAGES = 4096,
    LANDFIT_EDGES = 32768,
    LANDFIT_BUCK_TARGETS = 1024,
    LANDFIT_BUCK_ARGS = 8192,
    LANDFIT_BUCK_ITEMS = 8192,
    LANDFIT_BUCK_NAMES = 64,
    LANDFIT_HISTORY = 4096,
    LANDFIT_FOLDER_STORE = 262144,
    LANDFIT_PATH_STORE = 262144,
    LANDFIT_LIST_BYTES = 8388608,
    LANDFIT_DIFF_BYTES = 8388608,
    LANDFIT_BLOB_BYTES = 1048576,
    LANDFIT_COMMIT_BYTES = 131072,
    LANDFIT_GUARD_BYTES = 65536,
    LANDFIT_JOIN_BYTES = 4194304,
    LANDFIT_WHY_BYTES = LANDORDER_WHY_BYTES + 1,
    LANDFIT_FOLDER_BYTES = 2048,
    LANDFIT_PATH_TEXT = 4096,
    LANDFIT_STACK_MOST = LANDORDER_CHANGES + 1,
    LANDFIT_DIGEST_HEX = 64
};

typedef enum landfit_git_status {
    LANDFIT_GIT_OK = 0,
    LANDFIT_GIT_CONFLICT,
    LANDFIT_GIT_MISSING,
    LANDFIT_GIT_ERROR
} landfit_git_status;

typedef struct landfit_commit_info {
    gitrun_id tree;
    gitrun_id parent;
    uint32_t parent_count;
    core_str_t author_name;
    core_str_t author_email;
    core_str_t message;
} landfit_commit_info;

typedef struct landfit_made_batch {
    const core_str_t *paths;
    uint32_t count;
    const char *made_dir;
    core_str_t failed_reason;
} landfit_made_batch;

typedef struct landfit_git_ops {
    landfit_git_status (*tree_of)(void *context, const gitrun_id *object, gitrun_id *tree);
    landfit_git_status (*read_commit)(void *context, const gitrun_id *commit, landfit_commit_info *info);
    landfit_git_status (*merge_base)(void *context, const gitrun_id *first, const gitrun_id *second, gitrun_id *base);
    landfit_git_status (*join)(void *context, const gitrun_join_order *order, gitrun_joined *joined);
    landfit_git_status (*diff_paths)(void *context, const gitrun_id *from, const gitrun_id *into, core_str_t *paths);
    landfit_git_status (*list_tree)(void *context, const gitrun_id *tree, core_str_t *listing);
    landfit_git_status (*read_blob)(void *context, const gitrun_id *object, core_str_t *bytes);
    landfit_git_status (*make_commit)(void *context, const gitrun_commit_order *order, gitrun_id *commit);
    landfit_git_status (*replace_made)(void *context, const gitrun_id *tree, landfit_made_batch *batch, gitrun_id *out_tree);
    uint32_t (*run_guard)(void *context, const gitrun_id *before, const gitrun_id *after);
} landfit_git_ops;

typedef struct landfit_options {
    bool make_commits;
    uint32_t take_back;
    const char *made_table;
    const char *made_dir;
    const char *guard_program;
    const char *order_hex;
    const char *git_program;
} landfit_options;

typedef struct landfit_edge {
    uint16_t from;
    uint16_t into;
} landfit_edge;

typedef struct landfit_graph {
    core_str_t packages[LANDFIT_PACKAGES];
    uint32_t package_count;
    landfit_edge edges[LANDFIT_EDGES];
    uint32_t edge_count;
    bool complete;
    char store[LANDFIT_FOLDER_STORE];
    size_t store_used;
    buckread_target targets[LANDFIT_BUCK_TARGETS];
    buckread_argument arguments[LANDFIT_BUCK_ARGS];
    buckread_item items[LANDFIT_BUCK_ITEMS];
    buckread_named names[LANDFIT_BUCK_NAMES];
} landfit_graph;

typedef struct landfit_folder_set {
    core_str_t items[LANDFIT_PACKAGES];
    uint32_t count;
    char store[LANDFIT_FOLDER_STORE];
    size_t store_used;
    bool incomplete;
} landfit_folder_set;

typedef struct landfit_room {
    landorder order;
    landorder fitted;
    gitrun_id stack_trees[LANDFIT_STACK_MOST];
    gitrun_id stack_commits[LANDFIT_STACK_MOST];
    madefiles_table made;
    landfit_graph graph;
    landfit_folder_set buck_dirs;
    landfit_folder_set undone_dirs;
    landfit_folder_set step_dirs;
    char made_text[LANDFIT_BLOB_BYTES];
    size_t made_len;
    char list_copy[LANDFIT_LIST_BYTES];
    size_t list_len;
    char conflict_store[LANDFIT_PATH_STORE];
    size_t conflict_used;
    core_str_t conflict_paths[LANDORDER_PATHS];
    char folder_out[LANDORDER_CHANGES][LANDFIT_FOLDER_BYTES];
    size_t folder_used[LANDORDER_CHANGES];
    char tree_hex[LANDORDER_CHANGES][GITRUN_ID_BYTES + 1];
    char made_hex[LANDORDER_CHANGES][GITRUN_ID_BYTES + 1];
    char offer_store[LANDMARK_MESSAGE_BYTES + 1];
    char message_store[LANDMARK_MESSAGE_BYTES + 1];
    char author_store[GITRUN_PERSON_BYTES + 1];
    char email_store[GITRUN_PERSON_BYTES + 1];
    char why_store[LANDFIT_WHY_BYTES];
    char order_hex[LANDFIT_DIGEST_HEX + 1];
    bool marked[LANDFIT_PACKAGES];
} landfit_room;

typedef struct landfit_git_state {
    gitrun handle;
    posix_clock_t clock;
    pproc_t process;
    char program[GITRUN_PATH_BYTES + 1];
    char home[GITRUN_PATH_BYTES + 1];
    const char *made_table;
    const char *guard_program;
    char join_buf[LANDFIT_JOIN_BYTES];
    char list_buf[LANDFIT_LIST_BYTES];
    char diff_buf[LANDFIT_DIFF_BYTES];
    char blob_buf[LANDFIT_BLOB_BYTES];
    char commit_buf[LANDFIT_COMMIT_BYTES];
    char guard_buf[LANDFIT_GUARD_BYTES];
    char work_buf[LANDFIT_COMMIT_BYTES];
    char text[GITRUN_TEXT_BYTES];
    char *arguments[GITRUN_WORDS];
    char *environment[GITRUN_WORDS];
    uint32_t argument_count;
    uint32_t environment_count;
    size_t text_used;
    bool words_fit;
    int32_t code;
    size_t output_used;
    size_t said_used;
    char said[GITRUN_SAID_BYTES];
    core_str_t input;
    uint32_t temp_seq;
} landfit_git_state;

bool landfit_git_init(landfit_git_state *state, const landfit_options *options, const char *repository);
const landfit_git_ops *landfit_git_table(void);
void landfit_temp_end(void);

bool landfit_parse_commit(core_str_t raw, landfit_commit_info *info);
bool landfit_parse_author_line(core_str_t line, core_str_t *name, core_str_t *email);
uint32_t landfit_parse_guard(core_str_t output, int32_t code, size_t changed);
bool landfit_guard_paths(char *paths, size_t length);
bool landfit_path_is_layout(core_str_t path);
bool landfit_diff_has_layout(core_str_t diff_paths);
core_str_t landfit_nearest_buck(core_str_t path, const landfit_folder_set *buck_dirs);
bool landfit_folder_add(landfit_folder_set *set, core_str_t folder);
bool landfit_folder_has(const landfit_folder_set *set, core_str_t folder);
void landfit_collapse_folders(landfit_folder_set *set, landorder_step *step, char *store, size_t *used);
typedef enum landfit_path_kind {
    LANDFIT_PATH_MISSING = 0,
    LANDFIT_PATH_REGULAR,
    LANDFIT_PATH_DIR,
    LANDFIT_PATH_UNSAFE
} landfit_path_kind;

bool landfit_collect_conflicts(core_str_t raw, landfit_room *room, uint32_t *found, uint32_t *kept);
bool landfit_relative_safe(core_str_t path);
bool landfit_copy_repo_path(core_str_t repository, char out[GITRUN_PATH_BYTES + 1]);
landfit_git_status landfit_check_made_with(const char *base, core_str_t rel,
                                           landfit_path_kind (*probe)(const char *path));
landfit_git_status landfit_check_made_file(const char *base, core_str_t rel);

void landfit_graph_reset(landfit_graph *graph);
int32_t landfit_graph_add_package(landfit_graph *graph, core_str_t package);
int32_t landfit_graph_find_package(const landfit_graph *graph, core_str_t package);
bool landfit_graph_add_buck(landfit_graph *graph, core_str_t package, core_str_t text);
bool landfit_graph_mark_users(const landfit_graph *graph, const landfit_folder_set *targets, bool *marked);
uint32_t landfit_graph_classify(const landfit_graph *graph, const landfit_folder_set *undone,
                                const landfit_folder_set *changed, const bool *marked);

bool landfit_run(landfit_room *room, const landfit_options *options, const landfit_git_ops *ops, void *context);
void landfit_write_refused(landfit_room *room, const char *order_hex, const char *why);

#endif
