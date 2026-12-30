#ifndef LIB_FMT_BUCKREAD_SRC_BUCKREAD_INTERNAL_H
#define LIB_FMT_BUCKREAD_SRC_BUCKREAD_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/buckread/buckread.h"

typedef struct buckread_reader {
    const char *bytes;
    size_t cur;
    size_t stop;
    core_str_t package;
    const buckread_memory *memory;
    uint32_t line;
    uint32_t depth;
    uint32_t loaded;
    uint32_t globs;
    uint32_t names;
    buckread_answer answer;
} buckread_reader;

__attribute__((warn_unused_result)) bool buckread_is_digit(char byte);
__attribute__((warn_unused_result)) bool buckread_in_word(char byte);
__attribute__((warn_unused_result)) bool buckread_is(core_str_t text, const char *word);
__attribute__((warn_unused_result)) bool buckread_refuse(buckread_reader *reader, buckread_code code, core_str_t word, uint32_t line);
__attribute__((warn_unused_result)) bool buckread_refuse_here(buckread_reader *reader);
__attribute__((warn_unused_result)) bool buckread_refuse_full(buckread_reader *reader);
__attribute__((warn_unused_result)) core_str_t buckread_here(const buckread_reader *reader);
void buckread_take(buckread_reader *reader);
__attribute__((warn_unused_result)) char buckread_sign(buckread_reader *reader);
__attribute__((warn_unused_result)) uint32_t buckread_line(buckread_reader *reader);
__attribute__((warn_unused_result)) bool buckread_expect(buckread_reader *reader, char sign);
__attribute__((warn_unused_result)) bool buckread_open(buckread_reader *reader, char sign);
__attribute__((warn_unused_result)) bool buckread_goes_on(buckread_reader *reader, char close, uint32_t index);
__attribute__((warn_unused_result)) bool buckread_word(buckread_reader *reader, core_str_t *word);
__attribute__((warn_unused_result)) bool buckread_string(buckread_reader *reader, core_str_t *text);

__attribute__((warn_unused_result)) const buckread_named *buckread_named_list(const buckread_reader *reader, core_str_t name);
__attribute__((warn_unused_result)) bool buckread_list(buckread_reader *reader);
__attribute__((warn_unused_result)) bool buckread_value(buckread_reader *reader, bool *list);
__attribute__((warn_unused_result)) bool buckread_target_row(buckread_reader *reader, buckread_kind kind, core_str_t word, uint32_t line);

#endif
