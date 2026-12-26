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

bool buckread_is_digit(char byte);
bool buckread_in_word(char byte);
bool buckread_is(core_str_t text, const char *word);
bool buckread_refuse(buckread_reader *reader, buckread_code code, core_str_t word, uint32_t line);
bool buckread_refuse_here(buckread_reader *reader);
bool buckread_refuse_full(buckread_reader *reader);
core_str_t buckread_here(const buckread_reader *reader);
void buckread_take(buckread_reader *reader);
char buckread_sign(buckread_reader *reader);
uint32_t buckread_line(buckread_reader *reader);
bool buckread_expect(buckread_reader *reader, char sign);
bool buckread_open(buckread_reader *reader, char sign);
bool buckread_goes_on(buckread_reader *reader, char close, uint32_t index);
bool buckread_word(buckread_reader *reader, core_str_t *word);
bool buckread_string(buckread_reader *reader, core_str_t *text);

const buckread_named *buckread_named_list(const buckread_reader *reader, core_str_t name);
bool buckread_list(buckread_reader *reader);
bool buckread_value(buckread_reader *reader, bool *list);
bool buckread_target_row(buckread_reader *reader, buckread_kind kind, core_str_t word, uint32_t line);

#endif
