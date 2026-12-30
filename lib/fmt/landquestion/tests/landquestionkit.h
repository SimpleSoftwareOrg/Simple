#ifndef LIB_FMT_LANDQUESTION_TESTS_LANDQUESTIONKIT_H
#define LIB_FMT_LANDQUESTION_TESTS_LANDQUESTIONKIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/landquestion/landquestion.h"

enum { LANDQUESTIONKIT_LINES = 10, LANDQUESTIONKIT_BYTES = 2 * LANDQUESTION_TEXT_BYTES };

typedef struct landquestionkit_text {
    core_buf_t into;
    char bytes[LANDQUESTIONKIT_BYTES];
} landquestionkit_text;

__attribute__((warn_unused_result)) landquestion_digest landquestionkit_digest(uint8_t first);
__attribute__((warn_unused_result)) landquestion_digest landquestionkit_sum(core_str_t text);
__attribute__((warn_unused_result)) bool landquestionkit_same(const landquestion_digest *left, const landquestion_digest *right);
void landquestionkit_question(landquestion *question);
__attribute__((warn_unused_result)) core_str_t landquestionkit_write(landquestionkit_text *text, landquestion *question);
__attribute__((warn_unused_result)) core_str_t landquestionkit_line(core_str_t written, size_t wanted);
__attribute__((warn_unused_result)) core_str_t landquestionkit_with(landquestionkit_text *text, core_str_t written, const char *old, const char *fresh);
__attribute__((warn_unused_result)) landquestion_refusal landquestionkit_refused(core_str_t written);

#endif
