#ifndef LIB_FMT_INCLUDES_INCLUDES_H
#define LIB_FMT_INCLUDES_INCLUDES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"

enum {
    INCLUDES_BYTES = 16777216,
    INCLUDES_PATH_BYTES = 256,
    INCLUDES_FILES = 4096,
    INCLUDES_ROWS = 1024,
    INCLUDES_SLOTS = 8192,
    INCLUDES_NAME_BYTES = 524288
};

typedef enum {
    INCLUDES_NOTHING = 0,
    INCLUDES_QUOTED,
    INCLUDES_ANGLED,
    INCLUDES_UNCLEAR,
    INCLUDES_ASKS,
    INCLUDES_EMBED,
    INCLUDES_BINARY,
    INCLUDES_CLOCK
} includes_kind;

typedef struct includes_row {
    core_str_t name;
    uint32_t line;
    includes_kind kind;
} includes_row;

typedef enum { INCLUDES_READ = 0, INCLUDES_FULL, INCLUDES_TOO_LARGE, INCLUDES_NOT_TEXT, INCLUDES_GONE } includes_code;

typedef struct includes_answer {
    includes_code code;
    uint32_t count;
} includes_answer;

typedef struct includes_path {
    size_t length;
    char bytes[INCLUDES_PATH_BYTES];
} includes_path;

typedef struct includes_port {
    void *context;
    bool (*has)(void *context, core_str_t path);
    bool (*read)(void *context, core_str_t path, core_str_t *text);
    const core_str_t *roots;
    uint32_t root_count;
} includes_port;

typedef struct includes_file {
    uint32_t name_at;
    uint32_t name_length;
    uint32_t from;
    uint32_t line;
    includes_kind unsafe;
    uint32_t unsafe_line;
    bool there;
} includes_file;

typedef struct includes_needs {
    uint32_t count;
    uint32_t name_bytes;
    includes_file files[INCLUDES_FILES];
    uint16_t slots[INCLUDES_SLOTS];
    includes_row rows[INCLUDES_ROWS];
    char names[INCLUDES_NAME_BYTES];
} includes_needs;

__attribute__((warn_unused_result)) includes_answer includes_read(core_str_t text, includes_row *rows, uint32_t room);
__attribute__((warn_unused_result)) bool includes_find(const includes_port *port, core_str_t folder, const includes_row *row, includes_path *path);
__attribute__((warn_unused_result)) includes_answer includes_closure(const includes_port *port, core_str_t start, includes_needs *needs);

#endif
