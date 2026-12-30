#ifndef LIB_FMT_GITROWS_GITROWS_H
#define LIB_FMT_GITROWS_GITROWS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"

enum {
    GITROWS_PATH_MOST = 255,
    GITROWS_CONTENT_MOST = 16777216,
    GITROWS_OBJECT_SHORT = 40,
    GITROWS_OBJECT_LONG = 64,
    GITROWS_LINE_ROOM = 356
};

typedef enum gitrows_answer {
    GITROWS_MORE = 0,
    GITROWS_ROW,
    GITROWS_OBJECT,
    GITROWS_BYTES,
    GITROWS_WHOLE,
    GITROWS_MISSING,
    GITROWS_BAD_ROW,
    GITROWS_UNKNOWN_MODE,
    GITROWS_PATH_TOO_LONG,
    GITROWS_CONTENT_TOO_LONG
} gitrows_answer;

typedef enum gitrows_mode {
    GITROWS_NO_MODE = 0,
    GITROWS_PLAIN,
    GITROWS_EXECUTABLE,
    GITROWS_LINK,
    GITROWS_REPOSITORY
} gitrows_mode;

typedef enum gitrows_type {
    GITROWS_NO_TYPE = 0,
    GITROWS_BLOB,
    GITROWS_TREE,
    GITROWS_COMMIT,
    GITROWS_TAG
} gitrows_type;

typedef struct gitrows_row {
    uint64_t number;
    core_str_t object;
    core_str_t path;
    uint32_t size;
    gitrows_mode mode;
} gitrows_row;

typedef struct gitrows_piece {
    uint64_t number;
    core_str_t object;
    core_str_t bytes;
    uint32_t size;
    gitrows_type type;
} gitrows_piece;

typedef struct gitrows_line {
    uint32_t length;
    bool ended;
    char bytes[GITROWS_LINE_ROOM];
} gitrows_line;

typedef struct gitrows_listing {
    gitrows_line line;
    uint64_t number;
    gitrows_answer refused;
} gitrows_listing;

typedef struct gitrows_contents {
    gitrows_line line;
    uint64_t number;
    gitrows_answer refused;
    gitrows_type type;
    uint32_t object_length;
    uint32_t size;
    uint32_t left;
    bool in_object;
} gitrows_contents;

__attribute__((warn_unused_result)) gitrows_answer gitrows_listing_next(gitrows_listing *listing, core_str_t *rest, gitrows_row *row);
__attribute__((warn_unused_result)) bool gitrows_listing_over(const gitrows_listing *listing);
__attribute__((warn_unused_result)) gitrows_answer gitrows_contents_next(gitrows_contents *contents, core_str_t *rest, gitrows_piece *piece);
__attribute__((warn_unused_result)) bool gitrows_contents_over(const gitrows_contents *contents);

#endif
