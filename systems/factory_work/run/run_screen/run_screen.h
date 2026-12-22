#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_SCREEN_RUN_SCREEN_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_SCREEN_RUN_SCREEN_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clockwake.h"
#include "lib/mod/proc/catalog/proc_catalog.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/factory_work/run/catalog/run_catalog.h"
#include "systems/factory_work/run/run_output/run_output.h"

enum { RUN_SCREEN_IDLE = 0, RUN_SCREEN_STARTING = 1, RUN_SCREEN_RUNNING = 2, RUN_SCREEN_ENDED = 3 };

enum {
    RUN_SCREEN_END_NONE = 0,
    RUN_SCREEN_END_EXITED = 1,
    RUN_SCREEN_END_KILLED = 2,
    RUN_SCREEN_END_TIMED_OUT = 3,
    RUN_SCREEN_END_UNKNOWN = 4,
    RUN_SCREEN_END_REFUSED = 5
};

enum { RUN_SCREEN_WALL_MS = 3600000, RUN_SCREEN_ASK_S = 1, RUN_SCREEN_SIGNALED = 128, RUN_SCREEN_VIEW_BYTES = 49400 };

enum { RUN_SCREEN_ISSUE = 576, RUN_SCREEN_STREAM = PROC_STREAM_STDERR };

typedef struct run_view {
    uint64_t run_id;
    uint64_t log_first;
    uint64_t next;
    uint64_t total;
    uint32_t log_count;
    uint32_t text_bytes;
    uint32_t wake_s;
    int32_t code;
    uint8_t phase;
    uint8_t ending;
    uint8_t stopping;
    uint8_t briefed;
    uint8_t reserved[4];
    char text[RUN_OUTPUT_TEXT_MAX];
} run_view;

_Static_assert(sizeof(run_view) == RUN_SCREEN_VIEW_BYTES, "run.screen is 49,400 bytes");

typedef struct run_screen_state {
    run_view view;
} run_screen_state;

extern const ev_module run_screen_module;
extern const clockwake_probe run_screen_clock_probe;

bool run_screen_live(const run_view *screen);
bool run_screen_stoppable(const run_view *screen);
uint64_t run_screen_log_end(const run_view *screen);
uint64_t run_screen_total(const run_view *screen, const run_output_index *outputs);
uint64_t run_screen_ask_from(const run_view *screen, uint64_t total);
clockwake_need run_screen_need(const run_view *screen, const run_output_index *outputs);
void run_screen_begin(run_view *screen, uint64_t run_id);
void run_screen_merge(run_view *screen, const run_output_window *window, const unsigned char *text);

#endif
