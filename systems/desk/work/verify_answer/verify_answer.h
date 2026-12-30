#ifndef SYSTEMS_DESK_WORK_VERIFY_ANSWER_VERIFY_ANSWER_H
#define SYSTEMS_DESK_WORK_VERIFY_ANSWER_VERIFY_ANSWER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/playbook/playbook.h"

enum {
    VERIFY_ANSWER_REPLY_MAX = 256,
    VERIFY_ANSWER_STEPS_MAX = PLAYBOOK_STEPS_MAX
};

typedef struct verify_answer_result {
    uint16_t point_x;
    uint16_t point_y;
    uint8_t step_id;
    uint8_t answer_code;
    uint8_t reserved[2];
} verify_answer_result;

typedef struct verify_answer_steps {
    const uint8_t *ids;
    uint16_t count;
} verify_answer_steps;

__attribute__((warn_unused_result)) bool verify_answer_parse(uint8_t question_id, const verify_answer_steps *steps,
                                                             core_str_t reply, verify_answer_result *out);

#endif
