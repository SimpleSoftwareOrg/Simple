#ifndef LIB_DS_SHRUN_SHRUN_H
#define LIB_DS_SHRUN_SHRUN_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/ds/treerows/treerows.h"
#include "lib/fmt/shline/shline.h"

enum {
    SHRUN_FRAMES = 32,
    SHRUN_CAPTURES = 64,
    SHRUN_VARIABLES = 64,
    SHRUN_VALUES = 65536,
    SHRUN_CHANGES = 512,
    SHRUN_MADE_ROWS = SHRUN_CHANGES * 2,
    SHRUN_CHANNELS = 2,
    SHRUN_NOTES = 16,
    SHRUN_FOLDERS = 64,
    SHRUN_TURNS = 10000,
    SHRUN_PIPE = 16777216,
    SHRUN_POOL = 33554432,
    SHRUN_MADE = 16777216,
    SHRUN_WORDS = 8192,
    SHRUN_ARGUMENTS = 4096,
    SHRUN_LETTERS = 1048576,
    SHRUN_TEXT = 65536,
    SHRUN_PARTS = 16,
    SHRUN_CHUNK = 16384,
    SHRUN_STEP = 64,
    SHRUN_SHOWN = 65536,
    SHRUN_SIDE = 32000,
    SHRUN_NEAR = 4096
};

typedef enum shrun_answer {
    SHRUN_DONE = 0,
    SHRUN_MORE,
    SHRUN_FULL,
    SHRUN_NOT_OURS,
    SHRUN_STOPPED
} shrun_answer;

typedef enum shrun_kind {
    SHRUN_FILE = 0,
    SHRUN_GONE,
    SHRUN_FOLDER,
    SHRUN_NOTE
} shrun_kind;

typedef struct shrun_change {
    shrun_kind kind;
    treerows_mode mode;
    core_str_t path;
    core_str_t content;
} shrun_change;

typedef struct shrun_text {
    char *bytes;
    size_t most;
    size_t length;
} shrun_text;

typedef struct shrun shrun;

typedef struct shrun_ask {
    const core_str_t *words;
    size_t count;
    core_str_t input;
    core_str_t place;
    shrun *tree;
    bool has_input;
    bool input_is_file;
} shrun_ask;

typedef struct shrun_end {
    uint8_t exit_code;
    bool used_input;
    size_t changes;
    size_t work;
} shrun_end;

typedef struct shrun_tool {
    void *context;
    void (*begin)(void *context, const shrun_ask *ask);
    shrun_answer (*turn)(void *context, size_t budget, shrun_text *output, shrun_text *errors);
    void (*end)(void *context, shrun_end *end);
    bool (*change)(void *context, size_t index, shrun_change *change);
} shrun_tool;

typedef struct shrun_word {
    core_str_t name;
    const shrun_tool *tool;
    bool changes;
} shrun_word;

typedef struct shrun_call {
    const shline *line;
    const shrun_word *words;
    size_t count;
    core_str_t place;
    const treerows_port *tree;
    core_str_t input;
    bool has_input;
} shrun_call;

typedef enum shrun_stage {
    SHRUN_OPEN = 0,
    SHRUN_CHOOSE,
    SHRUN_BODY,
    SHRUN_TOOL
} shrun_stage;

typedef struct shrun_input {
    core_str_t text;
    bool given;
    bool is_file;
    bool used;
    char path[TREEROWS_PATH_ROOM];
} shrun_input;

typedef struct shrun_capture {
    size_t from;
    size_t length;
    bool is_file;
    bool append;
    char path[TREEROWS_PATH_ROOM];
} shrun_capture;

typedef struct shrun_frame {
    shrun_stage stage;
    uint16_t node;
    uint16_t at;
    uint8_t input_of;
    int8_t sinks[SHRUN_CHANNELS];
    uint8_t captures;
    uint8_t mark;
    uint8_t old_mark;
    uint8_t old_status;
    uint32_t turn;
    uint32_t words_from;
    uint32_t words_count;
    uint32_t letters_from;
    size_t high;
    const shrun_word *word;
    shrun_input own;
} shrun_frame;

typedef struct shrun_variable {
    core_str_t name;
    uint32_t from;
    uint32_t length;
} shrun_variable;

typedef struct shrun_made {
    uint8_t digest[TREEROWS_DIGEST_BYTES];
    core_str_t content;
} shrun_made;

typedef struct shrun_found {
    size_t shown;
    size_t path;
    bool taken;
    treerows_cursor cursor;
} shrun_found;

struct shrun {
    shrun_call call;
    shrun_answer answer;
    uint8_t status;
    size_t left;
    size_t turns;
    const char *stopped;
    treerows_view view;
    size_t depth;
    shrun_frame frames[SHRUN_FRAMES];
    size_t capture_count;
    shrun_capture captures[SHRUN_CAPTURES];
    size_t variable_count;
    uint8_t mark;
    shrun_variable variables[SHRUN_VARIABLES];
    uint32_t value_bytes;
    char values[SHRUN_VALUES];
    uint32_t word_count;
    core_str_t words[SHRUN_WORDS];
    uint32_t letter_count;
    char letters[SHRUN_LETTERS];
    size_t text_length;
    char text[SHRUN_TEXT];
    uint16_t chosen[SHLINE_NODES];
    shrun_found found[SHRUN_PARTS];
    char found_path[TREEROWS_PATH_ROOM];
    char found_shown[2 * TREEROWS_PATH_ROOM];
    size_t folder_count;
    char folders[SHRUN_FOLDERS][TREEROWS_PATH_ROOM];
    size_t note_count;
    core_str_t notes[SHRUN_NOTES];
    core_str_t last_word;
    treerows_overlay overlay;
    size_t made_count;
    bool defer_drop;
    shrun_made made[SHRUN_MADE_ROWS];
    size_t made_bytes;
    char contents[SHRUN_MADE];
    char chunk[SHRUN_CHANNELS][SHRUN_CHUNK];
    shrun_text spoken[SHRUN_CHANNELS];
    size_t low;
    size_t high;
    char pool[SHRUN_POOL];
};

typedef struct shrun_said {
    uint8_t exit_code;
    core_str_t output;
    core_str_t errors;
} shrun_said;

void shrun_begin(shrun *run, const shrun_call *call);
__attribute__((warn_unused_result)) shrun_answer shrun_turn(shrun *run, size_t budget);
__attribute__((warn_unused_result)) shrun_said shrun_result(const shrun *run);
__attribute__((warn_unused_result)) size_t shrun_change_count(const shrun *run);
__attribute__((warn_unused_result)) bool shrun_change_at(const shrun *run, size_t index, shrun_change *change);
void shrun_show(const shrun_said *said, shrun_text *into);
__attribute__((warn_unused_result)) bool shrun_tree_find(shrun *run, core_str_t path, treerows_entry *entry);
__attribute__((warn_unused_result)) bool shrun_tree_list(shrun *run, core_str_t folder, treerows_cursor *cursor, treerows_entry *entry);
__attribute__((warn_unused_result)) bool shrun_tree_bytes(shrun *run, const treerows_row *row, core_str_t *bytes);

#endif
