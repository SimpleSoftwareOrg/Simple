#ifndef LIB_FMT_DISKLINE_DISKLINE_H
#define LIB_FMT_DISKLINE_DISKLINE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum {
    DISKLINE_ROOT_MAX = 7,
    DISKLINE_STATE_WHOLE = 0,
    DISKLINE_STATE_TIME = 1,
    DISKLINE_STATE_UNREAD = 2,
    DISKLINE_STATE_DEPTH = 3,
    DISKLINE_NAME_MAX = 48,
    DISKLINE_ESCAPED_NAME_MAX = DISKLINE_NAME_MAX * 3,
    DISKLINE_PATH_MAX = 64,
    DISKLINE_ESCAPED_PATH_MAX = 1 + (DISKLINE_PATH_MAX - 1) * 3,
    DISKLINE_LONGEST_FREE = 6 + 2 + 2 + 21 + 21 + 21 + DISKLINE_ESCAPED_PATH_MAX + 3,
    DISKLINE_LONGEST_SIZE = 6 + 2 + 2 + 17 + 21 + 21 + 21 + 20 + 11 + 2 + 2 + DISKLINE_ESCAPED_NAME_MAX + 3,
    DISKLINE_LONGEST_FOUND = 6 + 2 + 17 + 2 + 2 + DISKLINE_ESCAPED_NAME_MAX + 3,
    DISKLINE_LONGEST_GONE = 6 + 2 + 17 + 2,
    DISKLINE_LONGEST_END = 6 + 2 + 11 + 2 + 2,
    DISKLINE_MAX = DISKLINE_LONGEST_SIZE
};

typedef enum {
    DISKLINE_NONE = 0,
    DISKLINE_FREE = 1,
    DISKLINE_SIZE = 2,
    DISKLINE_GONE = 3,
    DISKLINE_END = 4,
    DISKLINE_FOUND = 5
} diskline_kind;

typedef struct diskline {
    diskline_kind kind;
    uint8_t root;
    uint8_t state;
    uint8_t hidden;
    uint8_t cut;
    uint8_t done;
    uint8_t name_len;
    uint8_t path_len;
    uint32_t took_ms;
    uint32_t folders;
    uint64_t free_bytes;
    uint64_t size_bytes;
    uint64_t floor_bytes;
    uint64_t number;
    uint64_t bytes;
    uint64_t rebuild;
    uint64_t entries;
    int64_t newest_us;
    uint8_t name[DISKLINE_NAME_MAX];
    uint8_t path[DISKLINE_PATH_MAX];
} diskline;

_Static_assert(DISKLINE_LONGEST_FREE == 266, "longest FREE line is 266 bytes");
_Static_assert(DISKLINE_LONGEST_SIZE == 272, "longest SIZE line is 272 bytes");
_Static_assert(DISKLINE_LONGEST_FREE <= DISKLINE_MAX, "FREE fits in DISKLINE_MAX");
_Static_assert(DISKLINE_LONGEST_SIZE <= DISKLINE_MAX, "SIZE fits in DISKLINE_MAX");
_Static_assert(DISKLINE_LONGEST_FOUND <= DISKLINE_MAX, "FOUND fits in DISKLINE_MAX");
_Static_assert(DISKLINE_LONGEST_GONE <= DISKLINE_MAX, "GONE fits in DISKLINE_MAX");
_Static_assert(DISKLINE_LONGEST_END <= DISKLINE_MAX, "END fits in DISKLINE_MAX");

__attribute__((warn_unused_result)) bool diskline_write(core_buf_t *into, const diskline *line);
__attribute__((warn_unused_result)) bool diskline_read(core_str_t text, diskline *line);
__attribute__((warn_unused_result)) bool diskline_next(core_str_t *rest, core_str_t *text);

#endif
