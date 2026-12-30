#ifndef LIB_EDGE_RUNMETER_TESTS_RUNMETER_KIT_H
#define LIB_EDGE_RUNMETER_TESTS_RUNMETER_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/edge/runmeter/runmeter.h"

enum { RUNMETER_KIT_CLAUDE = 0, RUNMETER_KIT_AGY = 1, RUNMETER_KIT_OPENCODE = 2, RUNMETER_KIT_PRICES = 4 };

typedef struct runmeter_kit_use {
    const char *fresh;
    const char *cache_read;
    const char *cache_write;
    const char *out;
    const char *think;
} runmeter_kit_use;

extern runmeter runmeter_kit_meter;
extern const runmeter_price runmeter_kit_prices[RUNMETER_KIT_PRICES];
extern const runmeter_kit_use runmeter_kit_sample_use;
extern const runmeter_kit_use runmeter_kit_one_fresh;

void runmeter_kit_agy_init(core_buf_t *into, const char *model);
void runmeter_kit_agy_step(core_buf_t *into, const char *step, const char *state, const runmeter_kit_use *use);
void runmeter_kit_agy_result(core_buf_t *into, const runmeter_kit_use *use);
void runmeter_kit_opencode_start(core_buf_t *into);
void runmeter_kit_opencode_finish(core_buf_t *into, const char *cost, const runmeter_kit_use *use);
void runmeter_kit_claude_system(core_buf_t *into);
void runmeter_kit_claude_assistant(core_buf_t *into);
void runmeter_kit_claude_result(core_buf_t *into, const char *total);

__attribute__((warn_unused_result)) runmeter_run runmeter_kit_run(uint32_t row_index, const char *model, bool priced, runmeter_past past);
void runmeter_kit_write_amount(core_buf_t *said, const runmeter_amount *amount);
__attribute__((warn_unused_result)) bool runmeter_kit_feed(core_buf_t *said, core_str_t text, size_t piece);
__attribute__((warn_unused_result)) bool runmeter_kit_read(core_buf_t *said, const runmeter_run *run, core_str_t text, size_t piece);

#endif
