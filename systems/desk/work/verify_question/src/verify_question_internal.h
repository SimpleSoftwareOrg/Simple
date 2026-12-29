#ifndef SYSTEMS_DESK_WORK_VERIFY_QUESTION_SRC_VERIFY_QUESTION_INTERNAL_H
#define SYSTEMS_DESK_WORK_VERIFY_QUESTION_SRC_VERIFY_QUESTION_INTERNAL_H

#include <stdint.h>

typedef struct verify_question_face {
    const char *question_name;
    const char *const *answers;
    uint8_t answer_count;
} verify_question_face;

__attribute__((warn_unused_result)) const verify_question_face *verify_question_face_of(uint8_t question_id);
__attribute__((warn_unused_result)) const char *verify_question_rule_of(uint8_t question_id);
__attribute__((warn_unused_result)) const char *verify_question_field_name(uint8_t field_code);

#endif
