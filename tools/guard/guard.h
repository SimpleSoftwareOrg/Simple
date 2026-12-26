#ifndef TOOLS_GUARD_GUARD_H
#define TOOLS_GUARD_GUARD_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/ds/guardfiles/guardfiles.h"

enum {
    GUARD_FILE_BYTES = GUARDFILES_FILE_BYTES,
    GUARD_PATHS_BYTES = 4194304,
    GUARD_PATHS = 16384,
    GUARD_PATH_BYTES = 4096,
    GUARD_LINE_BYTES = 8192
};

extern const char guard_list_path[];

typedef enum guard_exit {
    GUARD_NOBODY = 0,
    GUARD_NO_ANSWER = 2,
    GUARD_TWO_READERS = 10,
    GUARD_OWNER = 11,
    GUARD_JUDGE_ALONE = 12
} guard_exit;

typedef enum guard_state { GUARD_MISSING = 0, GUARD_PLAIN, GUARD_NOT_PLAIN, GUARD_TOO_LARGE, GUARD_NOT_READ } guard_state;

typedef enum guard_why {
    GUARD_WHY_ANSWER = 0,
    GUARD_WHY_NO_LIST,
    GUARD_WHY_GONE,
    GUARD_WHY_NOT_PLAIN,
    GUARD_WHY_TOO_LARGE,
    GUARD_WHYS
} guard_why;

typedef enum guard_fault {
    GUARD_NO_FAULT = 0,
    GUARD_NO_PATHS,
    GUARD_PATHS_CUT,
    GUARD_TOO_MANY_PATHS,
    GUARD_LIST_NOT_READ,
    GUARD_FILE_NOT_READ,
    GUARD_IN_NEITHER,
    GUARD_FAULTS
} guard_fault;

typedef struct guard_file {
    char bytes[GUARD_FILE_BYTES + 1];
    size_t size;
    guard_state state;
} guard_file;

typedef struct guard_tree {
    void *context;
    guard_state (*read)(void *context, core_str_t path, guard_file *file);
} guard_tree;

typedef struct guard_change {
    guard_tree before;
    guard_tree after;
    core_str_t paths;
} guard_change;

typedef struct guard_found {
    guardfiles_answer answer;
    guard_why why;
} guard_found;

typedef struct guard_work {
    guardfiles_space space;
    guard_file list;
    guard_file before;
    guard_file after;
    guard_found found[GUARD_PATHS];
    char paths[GUARD_PATHS_BYTES + 1];
    char line[GUARD_LINE_BYTES];
} guard_work;

typedef struct guard_result {
    int32_t exit;
    guard_fault fault;
    uint32_t count;
    guardfiles_answer worst;
} guard_result;

typedef struct guard_sink {
    void *context;
    bool (*line)(void *context, core_str_t text);
} guard_sink;

typedef struct guard_sinks {
    guard_sink out;
    guard_sink err;
} guard_sinks;

guard_result guard_look(guard_work *work, const guard_change *change);
bool guard_print(guard_work *work, const guard_change *change, const guard_result *result, const guard_sinks *sinks);

int64_t guard_folder_open(const char *path);
void guard_folder_close(int64_t opened);
guard_tree guard_folder(int64_t *opened);

int32_t guard_run(guard_work *work, int32_t count, char *const *words, const guard_sinks *sinks);

#endif
