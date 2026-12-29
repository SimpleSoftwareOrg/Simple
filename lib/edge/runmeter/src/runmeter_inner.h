#ifndef LIB_EDGE_RUNMETER_SRC_RUNMETER_INNER_H
#define LIB_EDGE_RUNMETER_SRC_RUNMETER_INNER_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/edge/runmeter/runmeter.h"

struct runmeter_form {
    const char *program;
    const char *answer_type;
    const char *answer_state;
    const char *total_type;
    const char *paths[RUNMETER_PLACES];
};

__attribute__((warn_unused_result)) const runmeter_form *runmeter_form_of(const agentrow *row);
void runmeter_path_begin(runmeter *meter);
void runmeter_path_token(runmeter *meter, const jpull_tok_t *token);
__attribute__((warn_unused_result)) bool runmeter_line(runmeter *meter, runmeter_amount *amount);
__attribute__((warn_unused_result)) bool runmeter_whole(const runmeter *meter, runmeter_amount *amount);
__attribute__((warn_unused_result)) bool runmeter_dollars(core_str_t text, uint64_t *millionths);
__attribute__((warn_unused_result)) bool runmeter_priced(const runmeter *meter, const uint64_t *tokens, uint64_t *millionths);

#endif
