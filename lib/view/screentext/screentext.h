#ifndef LIB_VIEW_SCREENTEXT_SCREENTEXT_H
#define LIB_VIEW_SCREENTEXT_SCREENTEXT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"

typedef struct screentext_letter {
    size_t bytes;
    uint32_t code;
    bool hidden;
    uint8_t reserved[3];
} screentext_letter;

__attribute__((warn_unused_result)) screentext_letter screentext_letter_at(core_str_t text, size_t place);
__attribute__((warn_unused_result)) size_t screentext_letters(core_str_t text);
__attribute__((warn_unused_result)) bool screentext_blank(core_str_t text);
__attribute__((warn_unused_result)) bool screentext_has_hidden(core_str_t text);
__attribute__((warn_unused_result)) bool screentext_has_gap(core_str_t text);

__attribute__((warn_unused_result)) core_str_t screentext_folded(unsigned char *folded_text, size_t capacity, core_str_t text);
__attribute__((warn_unused_result)) uint32_t screentext_sign_at(core_str_t folded, size_t place);
__attribute__((warn_unused_result)) bool screentext_digit(uint32_t letter);
__attribute__((warn_unused_result)) bool screentext_has_address(core_str_t folded);
__attribute__((warn_unused_result)) bool screentext_has_telephone(core_str_t folded);

#endif
