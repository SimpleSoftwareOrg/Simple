#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_TOOLS_TEXT_RUN_TOOLS_TEXT_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_TOOLS_TEXT_RUN_TOOLS_TEXT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/mod/project/catalog/project_book.h"
#include "systems/factory_work/run/catalog/run_catalog.h"
#include "systems/factory_work/run/hide/hide.h"
#include "systems/factory_work/run/run_book/run_book.h"
#include "systems/factory_work/run/run_book/run_book_issues.h"
#include "systems/factory_work/run/run_book/run_book_screen.h"

enum {
    RUN_TOOLS_TEXT_BYTES = 32768,
    RUN_TOOLS_LOG_BYTES = 32000,
    RUN_TOOLS_RUNS_SHOWN = 20,
    RUN_TOOLS_STALE_S = 300,
    RUN_TOOLS_LIST_MOST = 40,
    RUN_TOOLS_PATCH_BYTES = 8208
};

typedef struct run_tools_patch {
    uint64_t run_id;
    uint32_t bytes;
    uint32_t reserved;
    char rows[RUN_PATCH_ROWS_MAX];
} run_tools_patch;

typedef struct run_tools_row_view {
    const run_ledger_row *row;
    const run_tools_patch *patch;
    const run_ledger_book *book;
    const project_book *projects;
    const run_view *screen;
    int64_t now_us;
} run_tools_row_view;

_Static_assert(sizeof(run_tools_patch) == RUN_TOOLS_PATCH_BYTES, "the kept patch rows are 8,208 bytes");

__attribute__((warn_unused_result)) const char *run_tools_phase_word(uint8_t phase);
__attribute__((warn_unused_result)) const char *run_tools_state_word(const run_ledger_row *row);
__attribute__((warn_unused_result)) const char *run_tools_outcome_word(const run_ledger_row *row);
__attribute__((warn_unused_result)) const char *run_tools_unfinished_word(const run_ledger_row *row);
__attribute__((warn_unused_result)) const char *run_tools_cause_word(uint8_t cause);
__attribute__((warn_unused_result)) const char *run_tools_verdict_word(uint8_t verdict);
__attribute__((warn_unused_result)) const char *run_tools_pull_word(uint8_t state);
__attribute__((warn_unused_result)) const char *run_tools_stage_word(uint8_t stage);
__attribute__((warn_unused_result)) const char *run_tools_reason_word(uint8_t stage, uint8_t reason);

void run_tools_put(core_buf_t *text, const char *words);
void run_tools_put_number(core_buf_t *text, const char *before, uint64_t number, const char *after);
void run_tools_put_project(core_buf_t *text, const char *before, const project_book *projects, uint32_t project);
void run_tools_put_field(core_buf_t *text, core_str_t words);
void run_tools_put_hash(core_buf_t *text, const uint8_t *hash);
void run_tools_put_signed(core_buf_t *text, int32_t number);

void run_tools_say_marked(core_buf_t *text, uint32_t marked, const uint32_t *lines);
void run_tools_say_title(core_buf_t *text, const run_issues_book *book, const run_ledger_row *row);
__attribute__((warn_unused_result)) bool run_tools_issues_stale(const run_issues_book *book, int64_t now_us);
void run_tools_say_issues(core_buf_t *text, const run_issues_book *book, int64_t now_us);
void run_tools_say_runs(core_buf_t *text, const run_tools_row_view *asked);
void run_tools_say_run(core_buf_t *text, const run_tools_row_view *asked);
void run_tools_say_answers(core_buf_t *text, const run_ledger_row *row);
void run_tools_say_log(core_buf_t *text, const run_view *screen, const run_ledger_book *book);
__attribute__((warn_unused_result)) bool run_tools_say_only_one(core_buf_t *text, const char *before, const run_ledger_book *book, uint64_t run_id);
__attribute__((warn_unused_result)) bool run_tools_say_unchanged(core_buf_t *text, const char *before, const run_ledger_book *book, const run_ledger_row *row);

void run_tools_say_said(core_buf_t *text, const run_ledger_row *row);
__attribute__((warn_unused_result)) bool run_tools_working(const run_ledger_row *row);
void run_tools_say_answer(core_buf_t *text, const run_answered *answer, const run_tools_row_view *known);

#endif
