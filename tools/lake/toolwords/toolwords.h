#ifndef TOOLS_LAKE_TOOLWORDS_TOOLWORDS_H
#define TOOLS_LAKE_TOOLWORDS_TOOLWORDS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/mod/worktree/catalog/worktree_catalog.h"
#include "lib/rt/rawfile/rawfile.h"
#include "tools/lake/command/kind/command_kind.h"

enum {
    TOOLWORDS_OPEN = 4096,
    TOOLWORDS_KIND_BYTES = COMMAND_KIND_BYTES + 8,
    TOOLWORDS_LINE_BYTES = 320,
    TOOLWORDS_MEMORY_BYTES = RAWFILE_MAX_GROUP_BYTES + RAWFILE_COMMIT_BYTES
};

typedef enum toolwords_rc {
    TOOLWORDS_OK = 0,
    TOOLWORDS_USAGE,
    TOOLWORDS_MISSING,
    TOOLWORDS_READ,
    TOOLWORDS_FOREIGN,
    TOOLWORDS_OUTPUT,
    TOOLWORDS_TOO_MANY
} toolwords_rc;

typedef bool (*toolwords_write_fn)(void *context, const char *text, size_t length);

typedef struct toolwords_args {
    ports_kfs_t files;
    core_str_t name;
    uint16_t system;
    uint16_t called_kind;
    uint16_t answered_kind;
    toolwords_write_fn write;
    void *context;
    unsigned char *memory;
    uint32_t memory_bytes;
} toolwords_args;

typedef struct toolwords_call {
    uint64_t call;
    uint64_t workspace;
    int64_t time_us;
    int64_t began_us;
    bool began_known;
    bool is_short;
    uint8_t kind_length;
    char kind[TOOLWORDS_KIND_BYTES];
} toolwords_call;

typedef struct toolwords_counts {
    uint64_t rows;
    uint64_t open;
    uint64_t without_time;
    uint64_t lone_answers;
    uint64_t torn_bytes;
} toolwords_counts;

typedef struct toolwords {
    toolwords_args args;
    toolwords_rc result;
    toolwords_counts counts;
    rawfile file;
    rawfile_guard guard;
    rawfile_opened opened;
    uint32_t count;
    toolwords_call calls[TOOLWORDS_OPEN];
    command_scan scan;
} toolwords;

toolwords_rc toolwords_run(toolwords *words, const toolwords_args *args);
bool toolwords_kind(command_scan *scan, core_str_t command, char kind[TOOLWORDS_KIND_BYTES], uint8_t *length);

#endif
