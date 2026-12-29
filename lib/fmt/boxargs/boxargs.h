#ifndef LIB_FMT_BOXARGS_BOXARGS_H
#define LIB_FMT_BOXARGS_BOXARGS_H

#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"

enum { BOXARGS_SMALLEST_MAJOR = 0, BOXARGS_SMALLEST_MINOR = 13, BOXARGS_SMALLEST_PATCH = 1, BOXARGS_VERSION_PARTS = 3 };

enum { BOXARGS_MOUNTS = 32, BOXARGS_PAIRS = 32, BOXARGS_COMMAND = 96, BOXARGS_LETTERS = 16384 };

enum { BOXARGS_WORDS = 384, BOXARGS_NUMBER_BYTES = 24, BOXARGS_STORE = 20480, BOXARGS_DIGEST_BYTES = 32 };

typedef enum boxargs_access { BOXARGS_READ_ONLY = 1, BOXARGS_WRITABLE, BOXARGS_MEMORY } boxargs_access;

typedef enum boxargs_refusal {
    BOXARGS_FINE = 0,
    BOXARGS_TOO_MANY,
    BOXARGS_TOO_LONG,
    BOXARGS_NO_LIMIT,
    BOXARGS_NO_PATH,
    BOXARGS_RESERVED_PATH,
    BOXARGS_NO_ACCESS,
    BOXARGS_SIZE_AND_ACCESS_DIFFER,
    BOXARGS_PLACE_TWICE,
    BOXARGS_READ_ONLY_INSIDE_WRITABLE,
    BOXARGS_NO_NAME,
    BOXARGS_NAME_TWICE,
    BOXARGS_NO_COMMAND,
    BOXARGS_NO_FILTER,
    BOXARGS_NO_HASH,
    BOXARGS_NO_VERSION,
    BOXARGS_OLD_PROGRAM
} boxargs_refusal;

typedef struct boxargs_mount {
    char *from;
    char *to;
    uint64_t size;
    uint32_t access;
} boxargs_mount;

typedef struct boxargs_pair {
    char *name;
    char *value;
} boxargs_pair;

typedef struct boxargs_limits {
    uint64_t cpu_ms;
    uint64_t wall_ms;
    uint64_t memory_bytes;
    uint64_t processes;
    uint64_t open_files;
} boxargs_limits;

typedef struct boxargs {
    char *work;
    boxargs_limits limits;
    boxargs_mount mounts[BOXARGS_MOUNTS];
    boxargs_pair pairs[BOXARGS_PAIRS];
    uint32_t mount_count;
    uint32_t pair_count;
} boxargs;

typedef struct boxargs_list {
    char *words[BOXARGS_WORDS];
    char numbers[BOXARGS_MOUNTS + 1][BOXARGS_NUMBER_BYTES];
    uint32_t count;
} boxargs_list;

typedef struct boxargs_versions {
    uint64_t found[BOXARGS_VERSION_PARTS];
    uint64_t smallest[BOXARGS_VERSION_PARTS];
} boxargs_versions;

__attribute__((warn_unused_result)) boxargs_refusal boxargs_make(boxargs_list *list, const boxargs *box, char *const *command, const int32_t *filter);
__attribute__((warn_unused_result)) boxargs_refusal boxargs_digest(const boxargs *box, char store[BOXARGS_STORE], uint8_t digest[BOXARGS_DIGEST_BYTES]);
__attribute__((warn_unused_result)) boxargs_refusal boxargs_version(core_str_t text, boxargs_versions *versions);

#endif
