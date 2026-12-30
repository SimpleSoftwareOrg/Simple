#ifndef LIB_DS_SHTEXT_SHTEXT_H
#define LIB_DS_SHTEXT_SHTEXT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/ds/linematch/linematch.h"
#include "lib/ds/treerows/treerows.h"

enum {
    SHTEXT_WORDS = 4096,
    SHTEXT_FILES = 512,
    SHTEXT_INPUT = 16777216,
    SHTEXT_LINES = 1000000,
    SHTEXT_SPACE = 1048576,
    SHTEXT_SCRIPT = 65536,
    SHTEXT_COMMANDS = 32,
    SHTEXT_PATTERNS = 16,
    SHTEXT_KEYS = 8,
    SHTEXT_SPANS = 32,
    SHTEXT_SIGNS = 512,
    SHTEXT_BYTES = 256,
    SHTEXT_WORK = 33554432,
    SHTEXT_STEP = 64,
    SHTEXT_PIECES = 12,
    SHTEXT_SCRATCH = 128
};

typedef enum shtext_answer {
    SHTEXT_DONE = 0,
    SHTEXT_MORE,
    SHTEXT_FULL,
    SHTEXT_NOT_OURS,
    SHTEXT_FILE
} shtext_answer;

typedef enum shtext_place {
    SHTEXT_NO_PLACE = 0,
    SHTEXT_LINE,
    SHTEXT_LAST,
    SHTEXT_MATCH,
    SHTEXT_LINES_ON
} shtext_place;

typedef struct shtext_file {
    core_str_t path;
    core_str_t bytes;
} shtext_file;

typedef struct shtext_address {
    shtext_place kind;
    uint32_t pattern;
    uint64_t line;
} shtext_address;

typedef struct shtext_command {
    shtext_address first;
    shtext_address second;
    core_str_t text;
    uint64_t number;
    uint64_t end;
    uint32_t pattern;
    char letter;
    bool negated;
    bool open;
    bool closed;
    bool all;
    bool print;
    bool waits;
} shtext_command;

typedef struct shtext_pattern {
    linematch_program program;
    uint32_t repeated;
    bool unsure;
    bool touchy;
    bool slashed;
} shtext_pattern;

typedef struct shtext_memory {
    shtext_file files[SHTEXT_FILES];
    core_str_t lines[2][SHTEXT_LINES];
    char spaces[2][SHTEXT_SPACE];
    char script[SHTEXT_SCRIPT];
    char texts[SHTEXT_SCRIPT];
    uint8_t signs[2][SHTEXT_SIGNS];
    shtext_command commands[SHTEXT_COMMANDS];
    shtext_pattern patterns[SHTEXT_PATTERNS];
} shtext_memory;

typedef struct shtext_call {
    const core_str_t *words;
    size_t count;
    core_str_t input;
    core_str_t place;
    const treerows_port *tree;
    shtext_memory *memory;
    linematch_memory *matcher;
} shtext_call;

typedef struct shtext_text {
    char *bytes;
    size_t most;
    size_t length;
} shtext_text;

typedef struct shtext_counts {
    uint64_t replaced;
    uint64_t deleted;
    uint64_t added;
} shtext_counts;

typedef struct shtext_key {
    uint64_t first;
    uint64_t last;
    bool numeric;
    bool human;
    bool reverse;
} shtext_key;

typedef struct shtext_span {
    uint64_t low;
    uint64_t high;
} shtext_span;

typedef struct shtext_sorting {
    shtext_key keys[SHTEXT_KEYS];
    size_t key_count;
    size_t count;
    size_t side;
    size_t width;
    size_t left;
    size_t right;
    size_t middle;
    size_t high;
    size_t out;
} shtext_sorting;

typedef struct shtext_cutting {
    shtext_span spans[SHTEXT_SPANS];
    size_t span_count;
    char mode;
} shtext_cutting;

typedef struct shtext_changing {
    size_t counts[2];
    uint8_t change[SHTEXT_BYTES];
    bool drop[SHTEXT_BYTES];
    bool squeeze[SHTEXT_BYTES];
    uint32_t last;
} shtext_changing;

typedef struct shtext_editing {
    size_t command_count;
    size_t pattern_count;
    size_t script_length;
    size_t text_length;
    size_t place;
    size_t command;
    size_t side;
    uint64_t number;
    core_str_t line;
    core_str_t space;
    uint64_t written;
    bool has_script;
    bool kept;
    bool held;
    bool last;
    bool quits;
    bool begun;
} shtext_editing;

typedef struct shtext_run {
    shtext_call call;
    const struct shtext_word *word;
    uint8_t exit_code;
    bool finished;
    bool not_ours;
    bool to_errors;
    bool file_ready;
    bool single;
    size_t left;
    size_t pieces;
    size_t piece;
    core_str_t queue[SHTEXT_PIECES];
    size_t scratch_used;
    char scratch[SHTEXT_SCRATCH];
    uint32_t flags;
    char sign;
    bool has_sign;
    size_t file_count;
    size_t opened;
    size_t file;
    core_str_t source;
    uint64_t rest;
    bool ended;
    bool input_read;
    uint32_t stage;
    core_str_t before;
    uint64_t times;
    shtext_counts counts;
    shtext_sorting sorting;
    shtext_cutting cutting;
    shtext_changing changing;
    shtext_editing editing;
} shtext_run;

__attribute__((warn_unused_result)) bool shtext_knows(core_str_t word);
void shtext_begin(shtext_run *run, const shtext_call *call);
__attribute__((warn_unused_result)) shtext_answer shtext_turn(shtext_run *run, size_t budget, shtext_text *output, shtext_text *errors);

#endif
