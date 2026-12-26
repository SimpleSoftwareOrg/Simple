#ifndef TOOLS_LAKE_USAGE_MARKS_USAGE_MARKS_H
#define TOOLS_LAKE_USAGE_MARKS_USAGE_MARKS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "tools/lake/usage/lines/usage_lines.h"
#include "tools/lake/usage/list/usage_list.h"

enum { USAGE_MARK_TAIL_BYTES = 256 };

typedef struct usage_mark {
    uint64_t offset;
    uint64_t check;
} usage_mark;

typedef struct usage_marks {
    usage_list files;
    usage_mark *marks;
    uint64_t answers_bytes;
} usage_marks;

typedef enum { USAGE_MARK_SKIP = 0, USAGE_MARK_CONTINUE, USAGE_MARK_WHOLE } usage_mark_use;

bool usage_marks_read(usage_marks *marks, core_str_t text, const usage_list_kinds *kinds);
usage_mark_use usage_marks_rule(const usage_marks *marks, const usage_source *now, const usage_files *files,
                                usage_mark *mark);

bool usage_mark_seal(usage_mark *mark, const usage_files *files, core_str_t path);
void usage_mark_write(const usage_mark *mark, const usage_source *source, const usage_list_kinds *kinds,
                      core_buf_t *text);
void usage_marks_end(uint64_t answers_bytes, core_buf_t *text);

#endif
