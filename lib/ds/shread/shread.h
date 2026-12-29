#ifndef LIB_DS_SHREAD_SHREAD_H
#define LIB_DS_SHREAD_SHREAD_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/ds/treerows/treerows.h"

enum { SHREAD_WORDS = 4096, SHREAD_STEP = 64, SHREAD_SHOWN = 1024, SHREAD_SCRATCH = 128, SHREAD_PIECES = 12 };

typedef enum shread_answer { SHREAD_DONE = 0, SHREAD_MORE, SHREAD_FULL, SHREAD_NOT_OURS } shread_answer;

typedef struct shread_call {
    const core_str_t *words;
    size_t count;
    core_str_t input;
    core_str_t place;
    const treerows_port *tree;
    bool input_is_file;
} shread_call;

typedef struct shread_text {
    char *bytes;
    size_t most;
    size_t length;
} shread_text;

typedef struct shread_operands {
    size_t index;
    size_t given;
    bool plain;
} shread_operands;

typedef struct shread_spot {
    const treerows_row *row;
    size_t length;
    char path[TREEROWS_PATH_ROOM];
} shread_spot;

typedef struct shread_walk {
    core_str_t start;
    size_t root;
    size_t depth;
    shread_spot spot;
    treerows_cursor cursor;
} shread_walk;

typedef struct shread_ends {
    uint64_t need;
    size_t mark;
    bool backward;
    bool before;
    bool scanned;
    bool headed;
} shread_ends;

typedef struct shread_counts {
    uint64_t now[3];
    uint64_t total[3];
    uint64_t sizes;
    size_t width;
    bool measured;
    bool in_word;
} shread_counts;

typedef enum shread_list_stage {
    SHREAD_LIST_CHECK = 0,
    SHREAD_LIST_FILES,
    SHREAD_LIST_FOLDERS,
    SHREAD_LIST_HEADING,
    SHREAD_LIST_MEASURE,
    SHREAD_LIST_ROWS,
    SHREAD_LIST_ONWARD
} shread_list_stage;

typedef struct shread_list {
    shread_list_stage stage;
    bool headed;
    bool deeper;
    size_t files;
    size_t folders;
    size_t named;
    size_t picked;
    uint64_t blocks;
    size_t links_width;
    size_t size_width;
    treerows_cursor cursor;
} shread_list;

typedef struct shread_find {
    size_t terms;
    size_t next;
    size_t deepest;
    size_t prints;
    bool prints_itself;
    bool walking;
    bool judged;
} shread_find;

typedef struct shread_run {
    shread_call call;
    const struct shread_word *word;
    uint8_t exit_code;
    bool finished;
    bool not_ours;
    bool to_errors;
    size_t left;
    size_t pieces;
    size_t piece;
    core_str_t queue[SHREAD_PIECES];
    size_t scratch_used;
    char scratch[SHREAD_SCRATCH];
    char shown[SHREAD_SHOWN];
    uint32_t flags;
    char letter;
    core_str_t value;
    shread_operands operands;
    core_str_t name;
    core_str_t source;
    bool bare;
    bool open;
    bool input_read;
    bool in_line;
    uint64_t lines;
    size_t mark;
    shread_spot spot;
    shread_walk walk;
    shread_ends ends;
    shread_counts counts;
    shread_list list;
    shread_find find;
} shread_run;

__attribute__((warn_unused_result)) bool shread_knows(core_str_t word);
void shread_begin(shread_run *run, const shread_call *call);
__attribute__((warn_unused_result)) shread_answer shread_turn(shread_run *run, size_t budget, shread_text *output, shread_text *errors);

#endif
