#ifndef LIB_VIEW_FORM_SRC_FORM_TEXT_H
#define LIB_VIEW_FORM_SRC_FORM_TEXT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/view/form/form_read.h"

typedef enum form_sign { FORM_SIGN_KEPT = 0, FORM_SIGN_SPACE, FORM_SIGN_BREAK, FORM_SIGN_CONTROL, FORM_SIGN_DROPPED } form_sign;

typedef struct form_unit {
    size_t bytes;
    form_sign sign;
} form_unit;

enum { FORM_NOT_DIGIT = 10 };

__attribute__((warn_unused_result)) uint32_t form_digit_of(char symbol);
__attribute__((warn_unused_result)) char form_digit_sign(uint64_t value);
__attribute__((warn_unused_result)) bool form_utf8_whole(core_str_t typed);
__attribute__((warn_unused_result)) form_unit form_unit_at(core_str_t typed, size_t place);
__attribute__((warn_unused_result)) core_str_t form_trimmed(core_str_t typed);
void form_note(form_sentence *said, const char *text);
__attribute__((warn_unused_result)) form_rc form_fault(form_sentence *said, const char *text);
__attribute__((warn_unused_result)) form_rc form_open(core_str_t typed, bool required, core_str_t *bare, form_sentence *said);
void form_say_start(form_sentence *said, core_buf_t *line);
void form_say_u64(core_buf_t *line, uint64_t number);
void form_say_text(core_buf_t *line, const char *text);

#endif
