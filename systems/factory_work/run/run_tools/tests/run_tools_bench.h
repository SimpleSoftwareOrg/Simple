#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_TOOLS_TESTS_RUN_TOOLS_BENCH_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_TOOLS_TESTS_RUN_TOOLS_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/proc/catalog/proc_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/factory_work/run/catalog/run_catalog.h"
#include "systems/factory_work/run/run_disk/run_disk.h"
#include "systems/factory_work/run/run_issues/run_issues.h"
#include "systems/factory_work/run/run_keep/run_keep.h"
#include "systems/factory_work/run/run_ledger/run_ledger.h"
#include "systems/factory_work/run/run_order/run_order.h"
#include "systems/factory_work/run/run_output/run_output.h"
#include "systems/factory_work/run/run_screen/run_screen.h"
#include "systems/factory_work/run/run_tools/run_tools.h"

enum { RUN_TOOLS_BENCH_ARGS_MAX = 16384, RUN_TOOLS_BENCH_SECOND = 1000000, RUN_TOOLS_BENCH_FILL = 0x1A };

enum { RUN_TOOLS_BENCH_WORDS = 0x2B, RUN_TOOLS_BENCH_REPORT = 0x3C };

bool run_tools_bench_open(bool with_order);
bool run_tools_bench_open_disk(void);
int64_t run_tools_bench_now(void);
uint64_t run_tools_bench_seq(void);
uint64_t run_tools_bench_conn(uint32_t which);
evtest_rc run_tools_bench_call(uint16_t tool, uint32_t which, const char *args);
evtest_rc run_tools_bench_call_as(uint8_t caller, uint16_t tool, uint32_t which, core_str_t args);
evtest_rc run_tools_bench_call_bytes(uint16_t tool, uint32_t which, core_str_t args);
evtest_rc run_tools_bench_answer(const run_answered *answer);
evtest_rc run_tools_bench_brief_failed(uint64_t run_id, uint8_t reason);
evtest_rc run_tools_bench_patch(uint64_t run_id, const char *rows);
evtest_rc run_tools_bench_stored(uint64_t run_id, uint8_t stream, uint8_t fill);
evtest_rc run_tools_bench_window(uint64_t run_id, uint8_t stream, const char *lines);
evtest_rc run_tools_bench_restart(void);
evtest_rc run_tools_bench_end(uint16_t kind, uint64_t run_id);
evtest_rc run_tools_bench_refold(void);
void run_tools_bench_blob(const char *text);
void run_tools_bench_said_blobs(core_str_t words, const char *report);
bool run_tools_bench_shown(run_show_read *event);
bool run_tools_bench_words(run_said_read *event);
bool run_tools_bench_rows(const run_ledger_book *book);
bool run_tools_bench_project(uint32_t project, const char *name, const char *repository);
bool run_tools_bench_issues(const run_issues_book *book);
bool run_tools_bench_lists(const run_lists_table *table);
bool run_tools_bench_screen(const run_view *screen);
bool run_tools_bench_disk(const run_disk_state *disk);
uint32_t run_tools_bench_outputs(void);
uint32_t run_tools_bench_count(uint16_t kind);
bool run_tools_bench_asked(run_asked *asked);
bool run_tools_bench_started(run_start_asked *start);
bool run_tools_bench_named(run_project_asked *asked);
bool run_tools_bench_again(run_again_asked *asked, core_str_t *note);
bool run_tools_bench_said(uint32_t which, uint8_t is_error, core_str_t *said);
bool run_tools_bench_says(uint32_t which, uint8_t is_error, const char *text);
const run_tools_waits *run_tools_bench_waits(void);

#endif
