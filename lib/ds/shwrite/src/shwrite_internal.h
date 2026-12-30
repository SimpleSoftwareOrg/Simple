#ifndef LIB_DS_SHWRITE_SRC_SHWRITE_INTERNAL_H
#define LIB_DS_SHWRITE_SRC_SHWRITE_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/ds/shwrite/shwrite.h"

enum {
    SHWRITE_SIGN_MAX = 16,
    SHWRITE_COMPARE_LIMIT = 4194304,
    SHWRITE_SHOWN_MAX = 60,
    SHWRITE_DIGITS_MAX = 9,
    SHWRITE_LOOK_NONE = 0,
    SHWRITE_LOOK_FILE = 1,
    SHWRITE_LOOK_FOLDER = 2,
    SHWRITE_LOOK_LINK = 3,
    SHWRITE_LOOK_REPO = 4
};

typedef struct shwrite_work {
    const shwrite_call *call;
    shwrite_list *list;
    shwrite_said *said;
    core_buf_t text;
    core_str_t name;
    bool own;
    shwrite_answer answer;
} shwrite_work;

typedef struct shwrite_search {
    core_str_t text;
    core_str_t old;
    const uint32_t *steps;
    size_t place;
    size_t same;
} shwrite_search;

typedef struct shwrite_line {
    size_t number;
    size_t start;
    size_t end;
    core_str_t text;
} shwrite_line;

typedef struct shwrite_hunk {
    int64_t old_start;
    size_t old_count;
    size_t new_count;
    size_t patch_line;
    size_t body_start;
    size_t body_end;
} shwrite_hunk;

typedef struct shwrite_hunk_state {
    core_str_t path;
    core_str_t content;
    size_t done_line;
    size_t done_byte;
    int64_t shift;
    size_t hunks;
    size_t moved;
    bool ended_bare;
} shwrite_hunk_state;

typedef struct shwrite_patch_flags {
    int8_t strip;
    bool has_names;
    bool has_mode;
    bool has_from;
    bool has_to;
    bool started;
    treerows_mode mode;
    uint8_t kind;
    size_t start_line;
    core_str_t whole;
    core_str_t old_raw;
    core_str_t new_raw;
    core_str_t old_path;
    core_str_t new_path;
} shwrite_patch_flags;

__attribute__((warn_unused_result)) bool shwrite_is(core_str_t text, const char *word);
__attribute__((warn_unused_result)) bool shwrite_begins(core_str_t text, char byte);
__attribute__((warn_unused_result)) core_str_t shwrite_behind(core_str_t text, size_t bytes);
__attribute__((warn_unused_result)) bool shwrite_is_option(core_str_t word);
__attribute__((warn_unused_result)) bool shwrite_sign_ok(core_str_t sign);
__attribute__((warn_unused_result)) bool shwrite_line_next(core_str_t text, size_t *offset, shwrite_line *line);

void shwrite_say_begin(shwrite_work *work);
void shwrite_say_put(shwrite_work *work, const char *text);
void shwrite_say_str(shwrite_work *work, core_str_t text);
void shwrite_say_num(shwrite_work *work, uint64_t value);
void shwrite_say_end(shwrite_work *work);
__attribute__((warn_unused_result)) bool shwrite_refuse(shwrite_work *work, const char *text);
__attribute__((warn_unused_result)) bool shwrite_refuse_path(shwrite_work *work, core_str_t path, const char *after);
__attribute__((warn_unused_result)) bool shwrite_other(shwrite_work *work);
__attribute__((warn_unused_result)) bool shwrite_other_text(shwrite_work *work, const char *text);
__attribute__((warn_unused_result)) bool shwrite_other_path(shwrite_work *work, core_str_t path, const char *after);
__attribute__((warn_unused_result)) bool shwrite_other_quoted(shwrite_work *work, core_str_t word, const char *after);
__attribute__((warn_unused_result)) bool shwrite_refuse_option(shwrite_work *work, core_str_t word, const char *after);
__attribute__((warn_unused_result)) core_str_t shwrite_clip(core_str_t text);

__attribute__((warn_unused_result)) bool shwrite_ends_slash(core_str_t word);
__attribute__((warn_unused_result)) core_str_t shwrite_base(core_str_t path);
__attribute__((warn_unused_result)) bool shwrite_names_file(const shwrite_work *work, core_str_t word);
__attribute__((warn_unused_result)) bool shwrite_path(shwrite_work *work, core_str_t word, core_str_t *out);
__attribute__((warn_unused_result)) uint8_t shwrite_look(const shwrite_work *work, core_str_t path, treerows_entry *entry);
__attribute__((warn_unused_result)) bool shwrite_read_bytes(shwrite_work *work, core_str_t path, const treerows_row *row, core_str_t *out);
__attribute__((warn_unused_result)) bool shwrite_join(core_str_t folder, core_str_t name, char out[TREEROWS_PATH_ROOM], core_str_t *slice);

__attribute__((warn_unused_result)) shwrite_change *shwrite_find_change(shwrite_list *list, core_str_t path);
__attribute__((warn_unused_result)) shwrite_change *shwrite_add(shwrite_work *work, shwrite_kind kind, core_str_t path);
__attribute__((warn_unused_result)) bool shwrite_settle(shwrite_work *work);
__attribute__((warn_unused_result)) core_str_t shwrite_made_from(const shwrite_list *list, size_t start);

void shwrite_walk_begin(shwrite_work *work, core_str_t folder);
__attribute__((warn_unused_result)) bool shwrite_walk_next(shwrite_work *work);

void shwrite_learn(shwrite_search *search, uint32_t *steps);
__attribute__((warn_unused_result)) bool shwrite_next(shwrite_search *search, size_t *place);
void shwrite_near(shwrite_work *work, core_str_t text, core_str_t wanted);
__attribute__((warn_unused_result)) size_t shwrite_count_lines(core_str_t text, size_t limit);

__attribute__((warn_unused_result)) bool shwrite_run_write(shwrite_work *work);
__attribute__((warn_unused_result)) bool shwrite_run_replace(shwrite_work *work);
__attribute__((warn_unused_result)) bool shwrite_run_patch(shwrite_work *work);
__attribute__((warn_unused_result)) bool shwrite_run_tee(shwrite_work *work);
__attribute__((warn_unused_result)) bool shwrite_run_remove(shwrite_work *work);
__attribute__((warn_unused_result)) bool shwrite_run_move(shwrite_work *work);
__attribute__((warn_unused_result)) bool shwrite_run_copy(shwrite_work *work);
__attribute__((warn_unused_result)) bool shwrite_run_mkdir(shwrite_work *work);
__attribute__((warn_unused_result)) bool shwrite_run_touch(shwrite_work *work);
__attribute__((warn_unused_result)) bool shwrite_run_chmod(shwrite_work *work);

__attribute__((warn_unused_result)) bool shwrite_hunk_head(core_str_t line, size_t line_num, shwrite_hunk *hunk, bool *matched);
__attribute__((warn_unused_result)) bool shwrite_hunk_body(shwrite_work *work, core_str_t input, size_t *offset, shwrite_hunk *hunk);
__attribute__((warn_unused_result)) bool shwrite_hunk_apply(shwrite_work *work, core_str_t input, shwrite_hunk_state *state, const shwrite_hunk *hunk);
__attribute__((warn_unused_result)) bool shwrite_hunk_finish(shwrite_work *work, shwrite_hunk_state *state);

#endif
