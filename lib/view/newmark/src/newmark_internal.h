#ifndef LIB_VIEW_NEWMARK_SRC_NEWMARK_INTERNAL_H
#define LIB_VIEW_NEWMARK_SRC_NEWMARK_INTERNAL_H

#include "lib/base/core/buf.h"
#include "lib/view/newmark/newmark.h"

typedef struct newmark_part {
    const char *name;
    const char *type;
    const char *key;
    const char *json;
} newmark_part;

extern const newmark_part newmark_parts[];
extern const uint32_t newmark_part_count;

__attribute__((warn_unused_result)) const newmark_change *newmark_mine(const newmark_marks *marks, uint32_t number);
__attribute__((warn_unused_result)) const newmark_change *newmark_find(const newmark_marks *marks, uint64_t question);
__attribute__((warn_unused_result)) const newmark_change *newmark_at(const newmark_marks *marks, core_str_t place);
__attribute__((warn_unused_result)) bool newmark_in_sight(const newmark_marks *marks, const newmark_change *change);
__attribute__((warn_unused_result)) bool newmark_reach_known(const newmark_change *change);
void newmark_put(core_buf_t *line, const char *words);
void newmark_put_reach(const newmark_change *change, core_buf_t *line);
void newmark_put_link(const newmark_change *change, newmark_answered answer, core_buf_t *line);

extern const char newmark_more_words[];
extern const char newmark_back_words[];
extern const char newmark_back_follows[];

#endif
