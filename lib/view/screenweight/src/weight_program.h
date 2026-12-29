#ifndef LIB_VIEW_SCREENWEIGHT_SRC_WEIGHT_PROGRAM_H
#define LIB_VIEW_SCREENWEIGHT_SRC_WEIGHT_PROGRAM_H

#include "lib/fmt/jdom/jdom.h"

enum { WEIGHT_TEXTS = 16, WEIGHT_PROGRAM_HEAD = 8, WEIGHT_PROGRAM_STEP = 8, WEIGHT_NUMBER = 8 };

typedef struct weight_program {
    uint64_t bytes;
    uint64_t read;
    uint32_t steps;
    uint32_t open;
    uint32_t top;
    uint32_t held;
    uint32_t most;
    uint32_t count;
    core_str_t texts[WEIGHT_TEXTS];
} weight_program;

void weight_step(weight_program *program);
void weight_keep(weight_program *program, core_str_t text);
void weight_say(weight_program *program, core_str_t text);
void weight_number(weight_program *program);
void weight_call_end(weight_program *program, uint32_t held);
void weight_call_name(weight_program *program, core_str_t name);
__attribute__((warn_unused_result)) bool weight_template(weight_program *program, core_str_t text);
__attribute__((warn_unused_result)) bool weight_value(weight_program *program, const json_value_t *root);
__attribute__((warn_unused_result)) uint64_t weight_program_bytes(const weight_program *program);

#endif
