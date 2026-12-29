#ifndef LIB_DS_SHFIND_SHFIND_H
#define LIB_DS_SHFIND_SHFIND_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/ds/linematch/linematch.h"
#include "lib/ds/treerows/treerows.h"

enum {
    SHFIND_WORDS = 4096,
    SHFIND_PIECE = 4194304,
    SHFIND_STEP = 64,
    SHFIND_PATTERN = 4096,
    SHFIND_KEYS = 8,
    SHFIND_KEY_ROOM = 32,
    SHFIND_GLOBS = 32,
    SHFIND_SHOWN = 1024,
    SHFIND_SCRATCH = 64,
    SHFIND_PIECES = 8,
    SHFIND_LINKS = 4
};

typedef enum shfind_answer { SHFIND_DONE = 0, SHFIND_MORE, SHFIND_FULL, SHFIND_NOT_OURS } shfind_answer;

typedef enum shfind_stage {
    SHFIND_OPERAND = 0,
    SHFIND_WALK,
    SHFIND_CHECK,
    SHFIND_SEARCH,
    SHFIND_BEHIND,
    SHFIND_LEAD,
    SHFIND_SHOW,
    SHFIND_PARTS,
    SHFIND_CLOSE,
    SHFIND_HELP
} shfind_stage;

typedef struct shfind_call {
    const core_str_t *words;
    size_t count;
    core_str_t input;
    core_str_t place;
    const treerows_port *tree;
    linematch_memory *memory;
    bool has_input;
} shfind_call;

typedef struct shfind_text {
    char *bytes;
    size_t most;
    size_t length;
} shfind_text;

typedef struct shfind_reader {
    size_t index;
    size_t place;
    bool plain;
} shfind_reader;

typedef struct shfind_glob {
    core_str_t text;
    char letter;
} shfind_glob;

typedef struct shfind_options {
    uint32_t flags;
    uint32_t types;
    uint64_t before;
    uint64_t after;
    uint64_t around;
    uint64_t most;
    bool context;
    bool has_pattern;
    size_t operands;
    size_t glob_count;
    shfind_glob globs[SHFIND_GLOBS];
} shfind_options;

typedef struct shfind_key {
    size_t length;
    size_t first;
    size_t second;
    size_t next;
    bool hit;
    char text[SHFIND_KEY_ROOM];
} shfind_key;

typedef struct shfind_pattern {
    size_t length;
    size_t key_count;
    bool certain;
    bool edged;
    uint32_t uses;
    char text[SHFIND_PATTERN];
    shfind_key keys[SHFIND_KEYS];
    linematch_program program;
} shfind_pattern;

typedef struct shfind_spot {
    const treerows_row *row;
    size_t length;
    char path[TREEROWS_PATH_ROOM];
} shfind_spot;

typedef struct shfind_link {
    size_t root;
    size_t length;
    char path[TREEROWS_PATH_ROOM];
} shfind_link;

typedef struct shfind_walk {
    bool active;
    bool enter;
    size_t start;
    size_t root;
    size_t depth;
    size_t links;
    shfind_spot spot;
    shfind_spot target;
    treerows_cursor cursor;
    shfind_link link[SHFIND_LINKS];
} shfind_walk;

typedef struct shfind_file {
    core_str_t source;
    size_t checked;
    size_t searched;
    size_t begin;
    size_t end;
    size_t printed;
    size_t show;
    size_t shown_end;
    size_t window;
    size_t counted;
    size_t part;
    uint64_t number;
    uint64_t selected;
    uint64_t pending;
    bool explicit_name;
    bool binary;
    bool garbled;
    bool any_printed;
    bool found;
    bool trailing;
} shfind_file;

typedef struct shfind_run {
    shfind_call call;
    bool ripgrep;
    bool finished;
    bool not_ours;
    bool to_errors;
    bool failed;
    bool matched;
    bool used;
    bool bare;
    bool searched;
    bool input_read;
    uint8_t exit_code;
    shfind_stage stage;
    shfind_stage resume;
    size_t left;
    size_t pieces;
    size_t piece;
    core_str_t queue[SHFIND_PIECES];
    size_t scratch_used;
    char scratch[SHFIND_SCRATCH];
    shfind_reader reader;
    core_str_t name;
    size_t shown_length;
    char shown[SHFIND_SHOWN];
    shfind_options options;
    shfind_pattern pattern;
    shfind_walk walk;
    shfind_file file;
} shfind_run;

__attribute__((warn_unused_result)) bool shfind_knows(core_str_t word);
void shfind_begin(shfind_run *run, const shfind_call *call);
__attribute__((warn_unused_result)) shfind_answer shfind_turn(shfind_run *run, size_t budget, shfind_text *output, shfind_text *errors);

#endif
