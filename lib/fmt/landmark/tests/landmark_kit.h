#ifndef LIB_FMT_LANDMARK_TESTS_LANDMARK_KIT_H
#define LIB_FMT_LANDMARK_TESTS_LANDMARK_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/landmark/landmark.h"

enum { LANDMARK_KIT_BUFFER_BYTES = LANDMARK_MESSAGE_BYTES + 2 };

typedef struct landmark_kit_output {
    core_buf_t buf;
    char room[LANDMARK_KIT_BUFFER_BYTES];
    landmark_refusal refusal;
} landmark_kit_output;

extern const char landmark_kit_question_hex[LANDMARK_QUESTION_HEX + 1];

void landmark_kit_fill_mark(landmark_mark *mark);
__attribute__((warn_unused_result)) bool landmark_kit_marks_equal(const landmark_mark *left, const landmark_mark *right);
__attribute__((warn_unused_result)) bool landmark_kit_changes_equal(const landmark_mark *left, const landmark_mark *right);
__attribute__((warn_unused_result)) bool landmark_kit_breaks_equal(const landmark_mark *left, const landmark_mark *right);
__attribute__((warn_unused_result)) core_str_t landmark_kit_write(landmark_kit_output *output, core_str_t message, const landmark_mark *mark);

#endif
