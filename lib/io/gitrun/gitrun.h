#ifndef LIB_IO_GITRUN_GITRUN_H
#define LIB_IO_GITRUN_GITRUN_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/io/posix_clock/posix_clock.h"
#include "lib/io/posix_proc/posix_proc.h"

enum {
    GITRUN_ID_BYTES = 40,
    GITRUN_NAME_BYTES = 255,
    GITRUN_PATH_BYTES = 1000,
    GITRUN_PERSON_BYTES = 200,
    GITRUN_MESSAGE_BYTES = 131072
};

enum {
    GITRUN_TIME_MS = 60000,
    GITRUN_END_MS = 2000,
    GITRUN_OUTPUT_BYTES = 4194304,
    GITRUN_SAID_BYTES = 400
};

enum { GITRUN_WORDS = 40, GITRUN_TEXT_BYTES = 8192 };

typedef enum gitrun_result {
    GITRUN_OK = 0,
    GITRUN_CONFLICT,
    GITRUN_SAID_NO,
    GITRUN_STRANGE_ANSWER,
    GITRUN_NOT_A_REPOSITORY,
    GITRUN_TOO_LATE,
    GITRUN_TOO_MUCH_OUTPUT,
    GITRUN_COULD_NOT_START,
    GITRUN_REFUSED
} gitrun_result;

typedef struct gitrun_id {
    char hex[GITRUN_ID_BYTES + 1];
} gitrun_id;

typedef struct gitrun_setup {
    const char *program;
    const char *home;
    char *output;
    size_t output_bytes;
    uint32_t time_ms;
} gitrun_setup;

typedef struct gitrun_list {
    char *words[GITRUN_WORDS];
    uint32_t count;
} gitrun_list;

typedef struct gitrun {
    gitrun_setup setup;
    posix_clock_t clock;
    pproc_t process;
    gitrun_list arguments;
    gitrun_list environment;
    core_str_t input;
    size_t text_used;
    size_t output_used;
    size_t said_used;
    int32_t code;
    bool ready;
    bool words_fit;
    char text[GITRUN_TEXT_BYTES];
    char said[GITRUN_SAID_BYTES];
} gitrun;

typedef struct gitrun_join_order {
    const gitrun_id *ours;
    const gitrun_id *theirs;
    const gitrun_id *ancestor;
} gitrun_join_order;

typedef struct gitrun_joined {
    gitrun_id tree;
    core_str_t paths;
} gitrun_joined;

typedef struct gitrun_commit_order {
    const gitrun_id *tree;
    const gitrun_id *parent;
    core_str_t person;
    core_str_t address;
    uint64_t seconds;
    core_str_t message;
} gitrun_commit_order;

typedef struct gitrun_move_order {
    core_str_t name;
    const gitrun_id *from;
    const gitrun_id *into;
} gitrun_move_order;

__attribute__((warn_unused_result)) bool gitrun_open(gitrun *git, const gitrun_setup *setup);
__attribute__((warn_unused_result)) bool gitrun_id_from(core_str_t text, gitrun_id *out_id);
__attribute__((warn_unused_result)) gitrun_result gitrun_tree_of(gitrun *git, const gitrun_id *commit, gitrun_id *tree);
__attribute__((warn_unused_result)) gitrun_result gitrun_id_of(gitrun *git, core_str_t name, gitrun_id *out_id);
__attribute__((warn_unused_result)) gitrun_result gitrun_is_before(gitrun *git, const gitrun_id *older, const gitrun_id *newer, bool *before);
__attribute__((warn_unused_result)) gitrun_result gitrun_join(gitrun *git, const gitrun_join_order *order, gitrun_joined *joined);
__attribute__((warn_unused_result)) bool gitrun_next_path(core_str_t *paths, core_str_t *path);
__attribute__((warn_unused_result)) gitrun_result gitrun_lay(gitrun *git, const gitrun_id *tree, const char *folder);
__attribute__((warn_unused_result)) gitrun_result gitrun_commit(gitrun *git, const gitrun_commit_order *order, gitrun_id *commit);
__attribute__((warn_unused_result)) gitrun_result gitrun_move(gitrun *git, const gitrun_move_order *order);
__attribute__((warn_unused_result)) int32_t gitrun_code(const gitrun *git);
__attribute__((warn_unused_result)) core_str_t gitrun_said(const gitrun *git);
__attribute__((warn_unused_result)) bool gitrun_read_joined(core_str_t answer, bool conflict, gitrun_joined *joined);

#endif
