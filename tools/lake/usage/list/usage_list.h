#ifndef TOOLS_LAKE_USAGE_LIST_USAGE_LIST_H
#define TOOLS_LAKE_USAGE_LIST_USAGE_LIST_H

#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/ds/slotindex/slotindex.h"

enum { USAGE_SOURCE_PATH_BYTES = 512 };

typedef enum {
    USAGE_LIST_OK = 0,
    USAGE_LIST_MALFORMED,
    USAGE_LIST_UNSORTED,
    USAGE_LIST_REPEATED,
    USAGE_LIST_FULL
} usage_list_rc;

typedef struct usage_list_kind {
    const char *word;
    uint32_t rank;
} usage_list_kind;

typedef struct usage_list_kinds {
    const usage_list_kind *kinds;
    uint32_t count;
} usage_list_kinds;

typedef struct usage_source {
    core_str_t account;
    core_str_t model;
    core_str_t path;
    uint64_t inode;
    uint64_t size;
    int64_t changed_us;
    uint32_t kind;
} usage_source;

typedef struct usage_list {
    usage_source *sources;
    slotindex *index;
    uint32_t capacity;
    uint32_t count;
    uint32_t line;
} usage_list;

usage_list_rc usage_list_read(usage_list *list, core_str_t text, const usage_list_kinds *kinds);

void usage_list_start(usage_list *list);
usage_list_rc usage_list_add(usage_list *list, core_str_t line, const usage_list_kinds *kinds);
const usage_source *usage_list_find(const usage_list *list, core_str_t path);
void usage_source_write(const usage_source *source, const usage_list_kinds *kinds, core_buf_t *line);

#endif
