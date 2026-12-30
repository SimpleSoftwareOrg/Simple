#ifndef LIB_VIEW_ARGPICK_SRC_ARGPICK_INTERNAL_H
#define LIB_VIEW_ARGPICK_SRC_ARGPICK_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/view/argpick/argpick.h"

typedef bool (*argpick_same)(core_str_t given, const char *word);

__attribute__((warn_unused_result)) args_rc argpick_broken(args_reader *reader);
void argpick_tell_bad(args_reader *reader, const args_field *field);
__attribute__((warn_unused_result)) args_rc argpick_refuse(args_reader *reader, const args_field *field);
__attribute__((warn_unused_result)) args_rc argpick_wrong(args_reader *reader, const args_field *field);
__attribute__((warn_unused_result)) args_rc argpick_member(args_reader *reader, const args_field *field, const void *value, const json_value_t **member);
__attribute__((warn_unused_result)) args_rc argpick_text(args_reader *reader, const args_field *field, const void *value, core_str_t *text);
void argpick_put(core_buf_t *text, const char *literal);
void argpick_tell(args_reader *reader, const args_keys *table, core_str_t given, const char *after);
void argpick_tell_unknown(args_reader *reader, const args_field *field, const args_keys *table, core_str_t given);
__attribute__((warn_unused_result)) bool argpick_fits(uint64_t number, const args_field *field);
__attribute__((warn_unused_result)) bool argpick_fits_signed(int64_t number, const args_field *field);
__attribute__((warn_unused_result)) bool argpick_all_digits(core_str_t text);
__attribute__((warn_unused_result)) bool argpick_digits(core_str_t text, size_t most, uint64_t limit, uint64_t *number);
__attribute__((warn_unused_result)) bool argpick_whole(const json_value_t *member, size_t most, uint64_t *number);
__attribute__((warn_unused_result)) bool argpick_cents(const json_value_t *member, int64_t *cents);
__attribute__((warn_unused_result)) bool argpick_rate(const json_value_t *member, int64_t *hundredths);
__attribute__((warn_unused_result)) bool argpick_exact(core_str_t given, const char *word);
__attribute__((warn_unused_result)) bool argpick_find(const args_keys *table, core_str_t given, argpick_same same, uint8_t *index);
__attribute__((warn_unused_result)) void *argpick_room(args_reader *reader, size_t count, size_t size, size_t align);

#endif
