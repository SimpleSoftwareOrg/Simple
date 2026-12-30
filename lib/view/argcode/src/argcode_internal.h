#ifndef LIB_VIEW_ARGCODE_SRC_ARGCODE_INTERNAL_H
#define LIB_VIEW_ARGCODE_SRC_ARGCODE_INTERNAL_H

#include <stddef.h>

#include "lib/view/argcode/argcode.h"

typedef bool (*argcode_shape)(core_str_t code);

typedef struct argcode_compacted {
    char bytes[ARGCODE_IBAN_MAX];
    size_t length;
} argcode_compacted;

__attribute__((warn_unused_result)) args_rc argcode_broken(args_reader *reader);
__attribute__((warn_unused_result)) args_rc argcode_refuse(args_reader *reader, const args_field *field);
__attribute__((warn_unused_result)) args_rc argcode_text(args_reader *reader, const args_field *field, const void *out, core_str_t *text);
__attribute__((warn_unused_result)) args_rc argcode_shaped(args_reader *reader, const args_field *field, core_str_t *value, argcode_shape shape);
__attribute__((warn_unused_result)) args_rc argcode_keep(args_reader *reader, core_str_t given, const argcode_compacted *code, core_str_t *value);
__attribute__((warn_unused_result)) bool argcode_compact(core_str_t given, argcode_compacted *code);
__attribute__((warn_unused_result)) bool argcode_compact_strict(core_str_t given, argcode_compacted *code);
__attribute__((warn_unused_result)) args_rc argcode_invoice_code(args_reader *reader, const args_field *field, core_str_t *value, argcode_shape shape);
__attribute__((warn_unused_result)) char argcode_upper(char symbol);
__attribute__((warn_unused_result)) bool argcode_digit(char symbol);
__attribute__((warn_unused_result)) bool argcode_capital(char symbol);
__attribute__((warn_unused_result)) bool argcode_capital_or_digit(char symbol);
__attribute__((warn_unused_result)) bool argcode_digits(core_str_t text, size_t from, size_t end);
__attribute__((warn_unused_result)) bool argcode_capitals(core_str_t text, size_t from, size_t end);
__attribute__((warn_unused_result)) bool argcode_capitals_or_digits(core_str_t text, size_t from);

#endif
