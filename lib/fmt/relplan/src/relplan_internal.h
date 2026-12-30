#ifndef LIB_FMT_RELPLAN_SRC_RELPLAN_INTERNAL_H
#define LIB_FMT_RELPLAN_SRC_RELPLAN_INTERNAL_H

#include "lib/fmt/relplan/relplan.h"

enum {
    RELPLAN_MINUTE_S = 60,
    RELPLAN_HOUR_S = 3600,
    RELPLAN_HUNDRED = 100,
    RELPLAN_TEN = 10
};

typedef struct relplan_cursor {
    core_str_t rest;
    uint32_t line;
    relplan_refusal *why;
} relplan_cursor;

__attribute__((warn_unused_result)) bool relplan_same(core_str_t text, const char *word);
__attribute__((warn_unused_result)) bool relplan_bad_text(core_str_t text);
__attribute__((warn_unused_result)) bool relplan_way_valid(relplan_way way);
__attribute__((warn_unused_result)) const char *relplan_kind_word(relplan_kind kind);
__attribute__((warn_unused_result)) relplan_kind relplan_find_kind(core_str_t word);
__attribute__((warn_unused_result)) bool relplan_name_ok(core_str_t text, size_t most, bool dots);
__attribute__((warn_unused_result)) bool relplan_line_ok(core_str_t line);
__attribute__((warn_unused_result)) bool relplan_refuse(relplan_cursor *cursor, relplan_reason reason, core_str_t word);
__attribute__((warn_unused_result)) bool relplan_refuse_at(relplan_refusal *why, relplan_reason reason, uint32_t line, core_str_t word);

__attribute__((warn_unused_result)) bool relplan_whole(core_str_t text, uint64_t least, uint64_t most, uint32_t *into);
__attribute__((warn_unused_result)) bool relplan_hundredths(core_str_t text, uint32_t least, uint32_t most, uint32_t *into);

__attribute__((warn_unused_result)) bool relplan_read_step(relplan_cursor *cursor, core_str_t line, relplan_step *step);
__attribute__((warn_unused_result)) bool relplan_rules(const relplan *plan, relplan_refusal *why);

#endif
