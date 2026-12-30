#ifndef SYSTEMS_DESK_WORK_VERIFY_QUESTION_VERIFY_QUESTION_H
#define SYSTEMS_DESK_WORK_VERIFY_QUESTION_VERIFY_QUESTION_H

#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/playbook/playbook.h"

typedef enum verify_question_rc {
    VERIFY_QUESTION_OK = 0,
    VERIFY_QUESTION_UNKNOWN_QUESTION = 1,
    VERIFY_QUESTION_BAD_REGION = 2,
    VERIFY_QUESTION_BAD_TARGET = 3,
    VERIFY_QUESTION_LABEL_TOO_LONG = 4,
    VERIFY_QUESTION_UNKNOWN_FIELD = 5,
    VERIFY_QUESTION_TOO_MANY_STEPS = 6,
    VERIFY_QUESTION_OUTPUT_TOO_SMALL = 7,
    VERIFY_QUESTION_BAD_LABEL = 8,
    VERIFY_QUESTION_BAD_ARG = 9
} verify_question_rc;

typedef struct verify_question_target {
    core_str_t label;
    const uint8_t *step_ids;
    uint16_t step_count;
    uint8_t field_code;
} verify_question_target;

typedef struct verify_question_output {
    char *buffer;
    size_t capacity;
    size_t prefix_bytes;
    size_t suffix_bytes;
} verify_question_output;

__attribute__((warn_unused_result)) verify_question_rc verify_question_build(uint8_t question_id, const playbook_rect_t *region,
                                          const verify_question_target *target,
                                          verify_question_output *out);

#endif
