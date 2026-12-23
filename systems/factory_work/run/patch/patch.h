#ifndef FACTORY_WORK_RUN_PATCH_PATCH_H
#define FACTORY_WORK_RUN_PATCH_PATCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    PATCH_FILES_MAX = 64,
    PATCH_BYTES_MAX = 262144,
    PATCH_PATH_MAX = 240,
    PATCH_ROWS_BYTES = 8192,
    PATCH_AGENT_NAMES = 16,
    PATCH_NO_FILE = 65535
};

typedef enum patch_verdict {
    PATCH_GOOD = 0, PATCH_EMPTY = 1, PATCH_MALFORMED = 2, PATCH_MANY_FILES = 3, PATCH_DENIED = 4, PATCH_LINK = 5,
    PATCH_SUBMODULE = 6, PATCH_BINARY = 7, PATCH_ODD_PATH = 8, PATCH_TOO_LARGE = 9, PATCH_BAD_MODE = 10
} patch_verdict;

typedef struct patch_sum {
    uint32_t added;
    uint32_t removed;
    uint32_t rows_bytes;
    uint16_t files;
    uint16_t bad_file;
    char rows[PATCH_ROWS_BYTES];
} patch_sum;

extern const char *const patch_agent_names[PATCH_AGENT_NAMES];

uint8_t patch_check(const unsigned char *bytes, size_t len, patch_sum *sum);
bool patch_hunk(const char *line, size_t len, uint32_t *old_lines, uint32_t *new_lines);
bool patch_path_ok(const char *path, size_t len);
bool patch_path_denied(const char *path, size_t len);

#endif
