#ifndef LIB_VIEW_ARGNUM_SRC_ARGNUM_INTERNAL_H
#define LIB_VIEW_ARGNUM_SRC_ARGNUM_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/str.h"
#include "lib/view/argnum/argnum.h"

typedef enum { ARGNUM_NUMBER_ONLY = 0, ARGNUM_NUMBER_OR_STRING, ARGNUM_STRING_ONLY } argnum_types;

__attribute__((warn_unused_result)) args_rc argnum_member_text(args_reader *reader, const args_field *field, argnum_types types, core_str_t *text);
__attribute__((warn_unused_result)) args_rc argnum_broken(args_reader *reader);
__attribute__((warn_unused_result)) args_rc argnum_refuse(args_reader *reader, const args_field *field);
__attribute__((warn_unused_result)) bool argnum_within(int64_t number, const args_field *field);
__attribute__((warn_unused_result)) bool argnum_digit(char symbol);
__attribute__((warn_unused_result)) bool argnum_hundredths(core_str_t text, size_t unit_digits, uint64_t *hundredths);

#endif
