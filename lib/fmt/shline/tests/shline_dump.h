#ifndef LIB_FMT_SHLINE_TESTS_SHLINE_DUMP_H
#define LIB_FMT_SHLINE_TESTS_SHLINE_DUMP_H

#include <stdbool.h>

#include "lib/base/core/buf.h"
#include "lib/fmt/shline/shline.h"

__attribute__((warn_unused_result)) bool shline_dump_whole(const shline *line);
__attribute__((warn_unused_result)) bool shline_dump_empty(const shline *line);
void shline_dump(core_buf_t *into, const shline *line);

#endif
