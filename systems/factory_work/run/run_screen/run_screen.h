#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_SCREEN_RUN_SCREEN_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_SCREEN_RUN_SCREEN_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clockwake.h"
#include "lib/mod/proc/catalog/proc_catalog.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/factory_work/run/catalog/run_catalog.h"
#include "systems/factory_work/run/run_book/run_book_screen.h"
#include "systems/factory_work/run/run_issues/run_issues.h"
#include "systems/factory_work/run/run_ledger/run_ledger.h"
#include "systems/factory_work/run/run_output/run_output.h"
#include "systems/factory_work/run/said_page/said_page.h"

enum {
    RUN_SCREEN_ASK_S = 1,
    RUN_SCREEN_ASKS = 6,
    RUN_SCREEN_BEAT_S = 10,
    RUN_SCREEN_DISK_S = 60,
    RUN_SCREEN_LOOK_US = 1000000
};

enum { RUN_SCREEN_STREAM = PROC_STREAM_STDERR };

typedef struct run_screen_scratch {
    char text[RUN_SHOW_TEXT_MAX + 1];
    said_page_room words;
} run_screen_scratch;

typedef struct run_screen_state {
    run_view view;
} run_screen_state;

extern const ev_module run_screen_module;
extern const clockwake_probe run_screen_clock_probe;

__attribute__((warn_unused_result)) clockwake_need run_screen_disk_need(const run_view *screen);
__attribute__((warn_unused_result)) bool run_screen_beats(const run_ledger_book *ledger);
__attribute__((warn_unused_result)) const run_output_stream *run_screen_lines_of(const run_output_index *outputs, uint64_t run_id);
__attribute__((warn_unused_result)) uint64_t run_screen_total_of(const run_output_index *outputs, uint64_t run_id);
__attribute__((warn_unused_result)) uint64_t run_screen_total(const run_view *screen, const run_output_index *outputs);
__attribute__((warn_unused_result)) uint64_t run_screen_ask_from(const run_view *screen, uint64_t total);
__attribute__((warn_unused_result)) clockwake_need run_screen_need(const run_view *screen, const run_output_index *outputs, const run_ledger_book *ledger);
void run_screen_begin(run_view *screen, uint64_t run_id);
void run_screen_turn(run_view *screen, uint64_t before);
void run_screen_keep_rows(run_view *screen, const char *rows, uint32_t len);
void run_screen_merge(run_view *screen, const run_output_window *window, const unsigned char *text);

#endif
