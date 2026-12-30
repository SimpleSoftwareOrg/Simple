#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/edge/runmeter/src/runmeter_inner.h"

static const runmeter_form runmeter_forms[] = {
    {
        .program = "agy",
        .answer_type = "step_update",
        .answer_state = "DONE",
        .total_type = NULL,
        .paths =
            {
                [RUNMETER_AT_TYPE] = "event",
                [RUNMETER_AT_STATE] = "step_update.state",
                [RUNMETER_AT_MODEL] = "init.model",
                [RUNMETER_AT_STEP] = "step_update.step_index",
                [RUNMETER_AT_COST] = NULL,
                [RUNMETER_AT_TOTAL] = NULL,
                [RUNMETER_AT_FRESH] = "step_update.usage.input_tokens",
                [RUNMETER_AT_CACHE_READ] = "step_update.usage.cache_read_tokens",
                [RUNMETER_AT_CACHE_WRITE] = NULL,
                [RUNMETER_AT_OUT] = "step_update.usage.output_tokens",
                [RUNMETER_AT_THINK] = NULL,
            },
    },
    {
        .program = "opencode",
        .answer_type = "step_finish",
        .answer_state = NULL,
        .total_type = NULL,
        .paths =
            {
                [RUNMETER_AT_TYPE] = "type",
                [RUNMETER_AT_STATE] = NULL,
                [RUNMETER_AT_MODEL] = NULL,
                [RUNMETER_AT_STEP] = NULL,
                [RUNMETER_AT_COST] = "part.cost",
                [RUNMETER_AT_TOTAL] = NULL,
                [RUNMETER_AT_FRESH] = "part.tokens.input",
                [RUNMETER_AT_CACHE_READ] = "part.tokens.cache.read",
                [RUNMETER_AT_CACHE_WRITE] = "part.tokens.cache.write",
                [RUNMETER_AT_OUT] = "part.tokens.output",
                [RUNMETER_AT_THINK] = "part.tokens.reasoning",
            },
    },
    {
        .program = "claude",
        .answer_type = NULL,
        .answer_state = NULL,
        .total_type = "result",
        .paths =
            {
                [RUNMETER_AT_TYPE] = "type",
                [RUNMETER_AT_STATE] = NULL,
                [RUNMETER_AT_MODEL] = NULL,
                [RUNMETER_AT_STEP] = NULL,
                [RUNMETER_AT_COST] = NULL,
                [RUNMETER_AT_TOTAL] = "total_cost_usd",
                [RUNMETER_AT_FRESH] = NULL,
                [RUNMETER_AT_CACHE_READ] = NULL,
                [RUNMETER_AT_CACHE_WRITE] = NULL,
                [RUNMETER_AT_OUT] = NULL,
                [RUNMETER_AT_THINK] = NULL,
            },
    },
};

const runmeter_form *runmeter_form_of(const agentrow *row) {
    core_str_t program;
    if (row == NULL || row->program == NULL) return NULL;
    program = core_str_from_cstr(row->program);
    for (size_t index = 0; index < sizeof runmeter_forms / sizeof runmeter_forms[0]; index++) {
        if (core_str_eq(program, core_str_from_cstr(runmeter_forms[index].program))) return &runmeter_forms[index];
    }
    return NULL;
}
