#ifndef TOOLS_LAKE_USAGE_COLLECT_SRC_USAGE_COLLECT_PARTS_H
#define TOOLS_LAKE_USAGE_COLLECT_SRC_USAGE_COLLECT_PARTS_H

#include <stdint.h>

#include "lib/base/core/str.h"
#include "tools/lake/usage/collect/usage_collect.h"

typedef struct usage_file_kind {
    core_str_t needle;
    usage_line_kind (*read)(usage_reading *reading, core_str_t line);
} usage_file_kind;

const usage_file_kind *usage_file_kind_of(uint32_t kind);

usage_collect_rc usage_tables_load(usage_collect *collect);
usage_collect_rc usage_tables_put(usage_collect *collect, usage_table table);
usage_collect_rc usage_tables_flush(usage_collect *collect);

#endif
