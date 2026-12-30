#ifndef LIB_FMT_LANDMARK_SRC_LANDMARK_TEXT_H
#define LIB_FMT_LANDMARK_SRC_LANDMARK_TEXT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

typedef struct landmark_join {
    core_str_t kept;
    size_t newlines;
} landmark_join;

extern const char landmark_key_breaks[];

__attribute__((warn_unused_result)) bool landmark_next_line(core_str_t text, size_t *index, core_str_t *line);
__attribute__((warn_unused_result)) bool landmark_is_folded(core_str_t line);
__attribute__((warn_unused_result)) bool landmark_take_prefix(core_str_t line, const char *key, core_str_t *value);
__attribute__((warn_unused_result)) size_t landmark_text_end(core_str_t message);
__attribute__((warn_unused_result)) bool landmark_last_paragraph(core_str_t message, size_t *para_start, size_t *para_end);
__attribute__((warn_unused_result)) uint32_t landmark_line_number(core_str_t text, size_t limit);
__attribute__((warn_unused_result)) landmark_join landmark_join_of(core_str_t message);
__attribute__((warn_unused_result)) bool landmark_has_room(const core_buf_t *into, size_t needed);

#endif
