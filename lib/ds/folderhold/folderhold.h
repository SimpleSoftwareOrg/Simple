#ifndef LIB_DS_FOLDERHOLD_FOLDERHOLD_H
#define LIB_DS_FOLDERHOLD_FOLDERHOLD_H

#include <stdint.h>

#include "lib/base/core/str.h"

enum { FOLDERHOLD_ROWS = 16384, FOLDERHOLD_PATHS_MOST = 32, FOLDERHOLD_PATH_BYTES = 128 };

typedef enum { FOLDERHOLD_RESERVED = 1, FOLDERHOLD_EXPECTED = 2 } folderhold_kind;

typedef struct folderhold_row {
    uint64_t owner;
    uint32_t kinds;
    uint32_t length;
    char path[FOLDERHOLD_PATH_BYTES];
} folderhold_row;

typedef struct folderhold {
    uint32_t count;
    uint32_t unused;
    folderhold_row rows[FOLDERHOLD_ROWS];
} folderhold;

_Static_assert(sizeof(folderhold_row) == 144, "a row is 144 bytes without a gap");
_Static_assert(sizeof(folderhold) == 2359304, "a book is 2,359,304 bytes without a gap");

typedef struct folderhold_wish {
    uint64_t owner;
    const core_str_t *paths;
    uint32_t count;
    folderhold_kind kind;
} folderhold_wish;

typedef enum {
    FOLDERHOLD_TAKEN = 0,
    FOLDERHOLD_NO_OWNER,
    FOLDERHOLD_UNKNOWN_KIND,
    FOLDERHOLD_BAD_COUNT,
    FOLDERHOLD_BAD_PATH,
    FOLDERHOLD_HELD,
    FOLDERHOLD_FULL
} folderhold_rc;

typedef struct folderhold_answer {
    uint64_t owner;
    core_str_t path;
    folderhold_rc rc;
    uint32_t index;
} folderhold_answer;

__attribute__((warn_unused_result)) folderhold_answer folderhold_ask(const folderhold *book, const folderhold_wish *wish);
__attribute__((warn_unused_result)) folderhold_answer folderhold_take(folderhold *book, const folderhold_wish *wish);
__attribute__((warn_unused_result)) uint32_t folderhold_meets(const folderhold *book, uint64_t owner, core_str_t path);
void folderhold_free(folderhold *book, uint64_t owner);
void folderhold_free_kind(folderhold *book, uint64_t owner, folderhold_kind kind);

#endif
