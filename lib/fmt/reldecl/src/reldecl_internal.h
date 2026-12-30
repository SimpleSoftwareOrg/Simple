#ifndef LIB_FMT_RELDECL_SRC_RELDECL_INTERNAL_H
#define LIB_FMT_RELDECL_SRC_RELDECL_INTERNAL_H

#include "lib/fmt/reldecl/reldecl.h"

typedef struct reldecl_cursor {
    core_str_t rest;
    uint32_t line;
    reldecl_refusal *why;
} reldecl_cursor;

typedef struct reldecl_number {
    int64_t value;
    bool share;
    bool sign;
} reldecl_number;

typedef struct reldecl_choice {
    const char *const *words;
    uint32_t count;
} reldecl_choice;

extern const reldecl_choice reldecl_row_words;
extern const reldecl_choice reldecl_unit_words;
extern const reldecl_choice reldecl_worse_words;

__attribute__((warn_unused_result)) bool reldecl_same(core_str_t text, const char *word);
__attribute__((warn_unused_result)) bool reldecl_name_valid(core_str_t text, size_t most);
__attribute__((warn_unused_result)) bool reldecl_field_valid(core_str_t text);

__attribute__((warn_unused_result)) bool reldecl_refuse(const reldecl_cursor *cursor, reldecl_reason reason, core_str_t word);
__attribute__((warn_unused_result)) bool reldecl_line_ok(const reldecl_cursor *cursor);
__attribute__((warn_unused_result)) bool reldecl_next_word(reldecl_cursor *cursor, core_str_t *word);
__attribute__((warn_unused_result)) bool reldecl_expect(reldecl_cursor *cursor, const char *wanted);

__attribute__((warn_unused_result)) bool reldecl_take_whole(core_str_t text, uint64_t most, uint64_t *value);
__attribute__((warn_unused_result)) bool reldecl_take_number(core_str_t text, reldecl_number *number);
void reldecl_put_number(core_buf_t *into, reldecl_number number);

__attribute__((warn_unused_result)) bool reldecl_read_row(reldecl_cursor *cursor, reldecl_row *row);
__attribute__((warn_unused_result)) bool reldecl_admit(const reldecl *decl, uint32_t before, const reldecl_row *row, const reldecl_cursor *cursor);

#endif
