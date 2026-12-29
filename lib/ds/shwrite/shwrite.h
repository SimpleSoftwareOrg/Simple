#ifndef LIB_DS_SHWRITE_SHWRITE_H
#define LIB_DS_SHWRITE_SHWRITE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/ds/treerows/treerows.h"

enum {
    SHWRITE_WORDS = 4096,
    SHWRITE_CHANGES = 512,
    SHWRITE_INPUT = 16777216,
    SHWRITE_ROOM = 16777217,
    SHWRITE_PATCH = 1048576,
    SHWRITE_OLD = 65536,
    SHWRITE_SHIFT = 200,
    SHWRITE_SAID = 2048
};

typedef enum shwrite_answer {
    SHWRITE_DONE = 0,
    SHWRITE_REFUSED,
    SHWRITE_NOT_OURS
} shwrite_answer;

typedef enum shwrite_kind {
    SHWRITE_FILE = 0,
    SHWRITE_GONE,
    SHWRITE_FOLDER
} shwrite_kind;

typedef struct shwrite_change {
    shwrite_kind kind;
    treerows_mode mode;
    core_str_t path;
    core_str_t content;
} shwrite_change;

typedef struct shwrite_call {
    const core_str_t *words;
    size_t count;
    core_str_t input;
    core_str_t place;
    const treerows_port *tree;
} shwrite_call;

typedef struct shwrite_save {
    core_str_t path;
    core_str_t content;
    bool append;
} shwrite_save;

typedef struct shwrite_walk {
    size_t root;
    size_t length;
    const treerows_row *row;
    treerows_cursor cursor;
    char path[TREEROWS_PATH_ROOM];
} shwrite_walk;

typedef struct shwrite_list {
    size_t count;
    bool passes_on;
    shwrite_change changes[SHWRITE_CHANGES];
    char paths[SHWRITE_CHANGES][TREEROWS_PATH_ROOM];
    core_buf_t made;
    shwrite_walk walk;
    uint32_t steps[SHWRITE_OLD];
    char room[SHWRITE_ROOM];
} shwrite_list;

typedef struct shwrite_said {
    uint8_t exit_code;
    size_t length;
    char text[SHWRITE_SAID];
} shwrite_said;

__attribute__((warn_unused_result)) bool shwrite_knows(core_str_t word);
__attribute__((warn_unused_result)) shwrite_answer shwrite_run(const shwrite_call *call, shwrite_list *list, shwrite_said *said);
__attribute__((warn_unused_result)) shwrite_answer shwrite_store(const shwrite_call *call, const shwrite_save *save, shwrite_list *list, shwrite_said *said);

#endif
