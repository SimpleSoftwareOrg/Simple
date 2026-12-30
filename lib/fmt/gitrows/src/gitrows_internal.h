#ifndef LIB_FMT_GITROWS_SRC_GITROWS_INTERNAL_H
#define LIB_FMT_GITROWS_SRC_GITROWS_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/gitrows/gitrows.h"

__attribute__((warn_unused_result)) bool gitrows_gather(gitrows_line *line, core_str_t *rest, char stop);
void gitrows_pass(core_str_t *rest, size_t length);
__attribute__((warn_unused_result)) bool gitrows_object_ok(core_str_t object);
__attribute__((warn_unused_result)) bool gitrows_number(core_str_t text, uint32_t *value);

#endif
