#ifndef FACTORY_WORK_RUN_PATCH_PATCH_H
#define FACTORY_WORK_RUN_PATCH_PATCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/ds/guardfiles/guardfiles.h"

enum {
    PATCH_FILES_MAX = 64,
    PATCH_BYTES_MAX = 262144,
    PATCH_PATH_MAX = 240,
    PATCH_ROWS_BYTES = 8192,
    PATCH_GUARD_ROWS_BYTES = 2048,
    PATCH_AGENT_NAMES = 16,
    PATCH_NO_FILE = 65535
};

typedef enum patch_verdict {
    PATCH_GOOD = 0, PATCH_EMPTY = 1, PATCH_MALFORMED = 2, PATCH_MANY_FILES = 3, PATCH_DENIED = 4, PATCH_LINK = 5,
    PATCH_SUBMODULE = 6, PATCH_BINARY = 7, PATCH_ODD_PATH = 8, PATCH_TOO_LARGE = 9, PATCH_BAD_MODE = 10
} patch_verdict;

typedef enum patch_guard_who { PATCH_GUARD_NOBODY = 0, PATCH_GUARD_READERS = 1, PATCH_GUARD_OWNER = 2 } patch_guard_who;

typedef struct patch_guard_ask {
    const char *rows;
    size_t rows_len;
    const char *list;
    size_t list_len;
    uint32_t file_count;
} patch_guard_ask;

typedef struct patch_guard_sum {
    uint32_t files;
    uint32_t owner_files;
    uint32_t unread_files;
    uint32_t rows_bytes;
    char rows[PATCH_GUARD_ROWS_BYTES];
} patch_guard_sum;

typedef struct patch_guard_room {
    guardfiles_space space;
    guardfiles_change changes[PATCH_FILES_MAX];
    guardfiles_answer answers[PATCH_FILES_MAX];
    patch_guard_sum sum;
} patch_guard_room;

typedef struct patch_sum {
    uint32_t added;
    uint32_t removed;
    uint32_t rows_bytes;
    uint16_t files;
    uint16_t bad_file;
    char rows[PATCH_ROWS_BYTES];
} patch_sum;

extern const char *const patch_agent_names[PATCH_AGENT_NAMES];

extern const char patch_guard_list_path[];

void patch_guard(const patch_guard_ask *ask, patch_guard_room *room);
__attribute__((warn_unused_result)) uint8_t patch_check(const unsigned char *bytes, size_t len, patch_sum *sum);
__attribute__((warn_unused_result)) bool patch_hunk(const char *line, size_t len, uint32_t *old_lines, uint32_t *new_lines);
__attribute__((warn_unused_result)) bool patch_path_ok(const char *path, size_t len);
__attribute__((warn_unused_result)) bool patch_path_denied(const char *path, size_t len);

#endif
