#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_SCREEN_SRC_RUN_SCREEN_WORDS_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_SCREEN_SRC_RUN_SCREEN_WORDS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/fmt/jw/jw.h"
#include "systems/factory_work/run/run_screen/run_screen_look.h"

const run_ledger_row *run_screen_row(const run_screen_sight *sight);
uint32_t run_screen_earlier(const run_screen_sight *sight);
uint32_t run_screen_issues_shown(const run_screen_sight *sight);
size_t run_screen_title_most(const run_screen_sight *sight);
bool run_screen_stopping(const run_screen_sight *sight);
void run_screen_put_word(core_buf_t *into, const char *word);
void run_screen_put_reason(core_buf_t *into, uint8_t stage, uint8_t reason);
void run_screen_put_verdict(core_buf_t *into, uint8_t verdict);
void run_screen_put_agent(core_buf_t *into, const run_ledger_row *row);
void run_screen_say_run(core_buf_t *into, const run_screen_sight *sight);
void run_screen_say_phase(core_buf_t *into, const run_screen_sight *sight);
void run_screen_say_time(core_buf_t *into, const run_screen_sight *sight);
void run_screen_say_facts(core_buf_t *into, const run_screen_sight *sight);
void run_screen_say_why(core_buf_t *into, const run_screen_sight *sight);
void run_screen_say_answer(core_buf_t *into, const run_screen_sight *sight);
void run_screen_say_listing(core_buf_t *into, const run_screen_sight *sight);
void run_screen_say_result(core_buf_t *into, const run_screen_sight *sight);
void run_screen_say_pull(core_buf_t *into, const run_screen_sight *sight);
void run_screen_say_file(core_buf_t *into, core_str_t row);
void run_screen_say_title(core_buf_t *into, core_str_t title, size_t most);
void run_screen_say_earlier(core_buf_t *into, const run_ledger_row *row);
void run_screen_put_count(core_buf_t *into, const char *before, uint64_t count, const char *after);
void run_screen_put_state(core_buf_t *into, const run_ledger_row *row);
const run_screen_patch *run_screen_shown_patch(const run_screen_sight *sight);
bool run_screen_patch_named(const run_screen_sight *sight);
bool run_screen_patch_noted(const run_screen_sight *sight);
bool run_screen_active(const run_screen_sight *sight);

#endif
