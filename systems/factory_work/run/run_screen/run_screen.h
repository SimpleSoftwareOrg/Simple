#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_SCREEN_RUN_SCREEN_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_SCREEN_RUN_SCREEN_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clockwake.h"
#include "lib/mod/proc/catalog/proc_catalog.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/factory_work/run/catalog/run_catalog.h"
#include "systems/factory_work/run/run_issues/run_issues.h"
#include "systems/factory_work/run/run_ledger/run_ledger.h"
#include "systems/factory_work/run/run_output/run_output.h"
#include "systems/factory_work/run/said_page/said_page.h"

enum {
    RUN_SCREEN_ASK_S = 1,
    RUN_SCREEN_BEAT_S = 10,
    RUN_SCREEN_ROWS_MAX = 2048,
    RUN_SCREEN_RESERVED = 1,
    RUN_SCREEN_PATCH_RESERVED = 5,
    RUN_SCREEN_PATCH_BYTES = 8160,
    RUN_SCREEN_VIEW_BYTES = 59624,
    RUN_SCREEN_LOOK_US = 1000000
};

enum { RUN_SCREEN_STREAM = PROC_STREAM_STDERR };

enum {
    RUN_SCREEN_AGE_NOW = 0,
    RUN_SCREEN_AGE_MINUTE = 1,
    RUN_SCREEN_AGE_FIVE = 2,
    RUN_SCREEN_AGE_QUARTER = 3,
    RUN_SCREEN_AGE_HOUR = 4,
    RUN_SCREEN_AGES = 5
};

typedef struct run_screen_read {
    uint64_t run_id;
    uint32_t parts;
    uint32_t reserved;
    uint8_t hash[RUN_SHOW_HASH_BYTES];
} run_screen_read;

typedef struct run_screen_patch {
    uint64_t run_id;
    uint64_t key;
    int64_t shown_us;
    uint32_t bytes;
    uint32_t part;
    uint32_t parts;
    uint32_t rows;
    uint32_t marked;
    uint32_t text_bytes;
    uint32_t lines[RUN_SHOW_LINES_MAX];
    run_screen_read read;
    uint8_t hash[RUN_SHOW_HASH_BYTES];
    uint8_t status;
    uint8_t open;
    uint8_t what;
    uint8_t reserved[RUN_SCREEN_PATCH_RESERVED];
    char text[RUN_SHOW_TEXT_MAX];
} run_screen_patch;

typedef struct run_view {
    uint64_t run_id;
    uint64_t log_first;
    uint64_t next;
    uint64_t total;
    uint64_t refused_run;
    int64_t now_us;
    uint32_t log_count;
    uint32_t text_bytes;
    uint32_t wake_s;
    uint32_t rows_bytes;
    uint8_t stopping;
    uint8_t answer;
    uint8_t verb;
    uint8_t reserved[RUN_SCREEN_RESERVED];
    uint32_t refused_issue;
    char rows[RUN_SCREEN_ROWS_MAX];
    char text[RUN_OUTPUT_TEXT_MAX];
    run_screen_patch patch;
} run_view;

_Static_assert(sizeof(run_screen_patch) == RUN_SCREEN_PATCH_BYTES, "the shown patch is 8,160 bytes");
_Static_assert(sizeof(run_view) == RUN_SCREEN_VIEW_BYTES, "run.screen is 59,624 bytes");

typedef struct run_screen_scratch {
    char text[RUN_SHOW_TEXT_MAX + 1];
    said_page_room words;
} run_screen_scratch;

typedef struct run_screen_state {
    run_view view;
} run_screen_state;

extern const ev_module run_screen_module;
extern const clockwake_probe run_screen_clock_probe;

bool run_screen_shows(const run_view *screen, const run_ledger_row *row);
bool run_screen_opened(const run_view *screen, const run_ledger_row *row);
bool run_screen_looked(const run_view *screen, int64_t now_us);
bool run_screen_beats(const run_ledger_book *ledger);
uint64_t run_screen_log_end(const run_view *screen);
uint64_t run_screen_total(const run_view *screen, const run_output_index *outputs);
uint64_t run_screen_ask_from(const run_view *screen, uint64_t total);
clockwake_need run_screen_need(const run_view *screen, const run_output_index *outputs, const run_ledger_book *ledger);
uint32_t run_screen_age(int64_t now_us, const run_issues_book *issues);
clockwake_need run_screen_fresh_need(void);
clockwake_need run_screen_age_need(int64_t now_us, const run_issues_book *issues);
void run_screen_begin(run_view *screen, uint64_t run_id);
void run_screen_keep_rows(run_view *screen, const char *rows, uint32_t len);
void run_screen_merge(run_view *screen, const run_output_window *window, const unsigned char *text);

#endif
