#ifndef LIB_DS_SHGIT_SHGIT_H
#define LIB_DS_SHGIT_SHGIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/ds/treerows/treerows.h"
#include "lib/fmt/textdiff/textdiff.h"

enum {
    SHGIT_WORDS = 4096,
    SHGIT_FILES = 4096,
    SHGIT_STEP = 64,
    SHGIT_NAME = 1040,
    SHGIT_SCRATCH = 512,
    SHGIT_PIECES = 16
};

typedef enum shgit_answer {
    SHGIT_DONE = 0,
    SHGIT_MORE,
    SHGIT_FULL,
    SHGIT_NOT_OURS
} shgit_answer;

typedef struct shgit_file {
    const treerows_row *before;
    const treerows_row *after;
    uint64_t added;
    uint64_t removed;
    bool binary;
    uint8_t length;
    char path[TREEROWS_PATH_ROOM];
} shgit_file;

typedef struct shgit_memory {
    uint32_t count;
    uint32_t order[SHGIT_FILES];
    shgit_file files[SHGIT_FILES];
    textdiff diff;
} shgit_memory;

typedef struct shgit_call {
    const core_str_t *words;
    size_t count;
    core_str_t place;
    core_str_t title;
    const treerows_port *work;
    const treerows_port *version;
    const treerows_port *latest;
    shgit_memory *memory;
} shgit_call;

typedef struct shgit_text {
    char *bytes;
    size_t most;
    size_t length;
} shgit_text;

typedef struct shgit_change {
    treerows_mode mode;
    core_str_t path;
    core_str_t content;
} shgit_change;

typedef enum shgit_verb {
    SHGIT_SAY = 0,
    SHGIT_STATUS,
    SHGIT_DIFF,
    SHGIT_BACK
} shgit_verb;

typedef enum shgit_look {
    SHGIT_WHOLE = 0,
    SHGIT_STAT,
    SHGIT_NAMES,
    SHGIT_LETTERS
} shgit_look;

typedef enum shgit_stage {
    SHGIT_CHECK = 0,
    SHGIT_WALK_WORK,
    SHGIT_WALK_BASE,
    SHGIT_SORT,
    SHGIT_COUNT,
    SHGIT_PRINT,
    SHGIT_END
} shgit_stage;

typedef struct shgit_ask {
    shgit_verb verb;
    shgit_look look;
    bool looked;
    bool plain;
    size_t first;
    const treerows_port *base;
} shgit_ask;

typedef struct shgit_walk {
    const treerows_row *row;
    size_t length;
    treerows_cursor cursor;
    char path[TREEROWS_PATH_ROOM];
} shgit_walk;

typedef struct shgit_sizes {
    size_t name;
    size_t digits;
    size_t graph;
    uint64_t most;
    uint64_t added;
    uint64_t removed;
} shgit_sizes;

typedef struct shgit_run {
    shgit_call call;
    shgit_ask ask;
    shgit_stage stage;
    uint8_t exit_code;
    bool finished;
    bool not_ours;
    bool to_errors;
    bool in_body;
    bool second;
    bool too_large;
    size_t left;
    size_t pieces;
    size_t piece;
    core_str_t queue[SHGIT_PIECES];
    size_t scratch_used;
    char scratch[SHGIT_SCRATCH];
    char names[2][SHGIT_NAME];
    size_t at;
    shgit_walk walk;
    shgit_sizes sizes;
} shgit_run;

__attribute__((warn_unused_result)) bool shgit_knows(core_str_t word);
void shgit_begin(shgit_run *run, const shgit_call *call);
__attribute__((warn_unused_result)) shgit_answer shgit_turn(shgit_run *run, size_t budget, shgit_text *output, shgit_text *errors);
__attribute__((warn_unused_result)) size_t shgit_change_count(const shgit_run *run);
__attribute__((warn_unused_result)) bool shgit_change_at(const shgit_run *run, size_t index, shgit_change *change);

#endif
