#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_BOOK_RUN_BOOK_SCREEN_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_BOOK_RUN_BOOK_SCREEN_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clockwake.h"
#include "systems/factory_work/run/catalog/run_catalog.h"
#include "systems/factory_work/run/run_book/run_book.h"
#include "systems/factory_work/run/run_book/run_book_issues.h"

enum {
    RUN_SCREEN_ROWS_MAX = 2048,
    RUN_SCREEN_PATCH_RESERVED = 5,
    RUN_SCREEN_PATCH_BYTES = 8160,
    RUN_SCREEN_GUARDS = 4,
    RUN_SCREEN_GUARD_MAX = 272,
    RUN_SCREEN_VIEW_BYTES = 64944
};

enum { RUN_SCREEN_NOTES = 4, RUN_SCREEN_NOTE_MAX = 1024, RUN_SCREEN_NOTE_RESERVED = 3, RUN_SCREEN_NOTE_BYTES = 1040 };

enum {
    RUN_SCREEN_AGE_NOW = 0,
    RUN_SCREEN_AGE_MINUTE = 1,
    RUN_SCREEN_AGE_FIVE = 2,
    RUN_SCREEN_AGE_QUARTER = 3,
    RUN_SCREEN_AGE_HOUR = 4,
    RUN_SCREEN_AGES = 5
};

enum { RUN_SCREEN_AGAIN_NONE = 0, RUN_SCREEN_AGAIN_ASKED = 1, RUN_SCREEN_AGAIN_ANSWERED = 2 };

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

typedef struct run_screen_note {
    uint64_t run_id;
    uint32_t bytes;
    uint8_t reserved[RUN_SCREEN_NOTE_RESERVED];
    uint8_t cut;
    char text[RUN_SCREEN_NOTE_MAX];
} run_screen_note;

typedef struct run_screen_guard {
    uint64_t run_id;
    uint16_t files;
    uint16_t owner_files;
    uint16_t unread_files;
    uint16_t bytes;
    char text[RUN_SCREEN_GUARD_MAX];
} run_screen_guard;

typedef struct run_view {
    uint64_t run_id;
    uint64_t log_first;
    uint64_t next;
    uint64_t total;
    uint64_t refused_run;
    uint64_t again_run;
    int64_t now_us;
    uint32_t log_count;
    uint32_t text_bytes;
    uint32_t wake_s;
    uint32_t rows_bytes;
    uint8_t stopping;
    uint8_t answer;
    uint8_t verb;
    uint8_t again;
    uint32_t refused_issue;
    char rows[RUN_SCREEN_ROWS_MAX];
    char text[RUN_OUTPUT_TEXT_MAX];
    run_screen_patch patch;
    run_screen_note notes[RUN_SCREEN_NOTES];
    run_screen_guard guards[RUN_SCREEN_GUARDS];
} run_view;

_Static_assert(sizeof(run_screen_patch) == RUN_SCREEN_PATCH_BYTES, "the shown patch is 8,160 bytes");
_Static_assert(sizeof(run_view) == RUN_SCREEN_VIEW_BYTES, "run.screen is 64,944 bytes");

_Static_assert(sizeof(run_screen_note) == RUN_SCREEN_NOTE_BYTES, "a kept note is 1,040 bytes");
__attribute__((warn_unused_result)) const run_screen_guard *run_screen_guard_of(const run_view *screen, uint64_t run_id);
__attribute__((warn_unused_result)) const run_screen_note *run_screen_note_of(const run_view *screen, uint64_t run_id);
__attribute__((warn_unused_result)) bool run_screen_note_withheld(const run_ledger_row *row);
__attribute__((warn_unused_result)) bool run_screen_shows(const run_view *screen, const run_ledger_row *row);
__attribute__((warn_unused_result)) bool run_screen_opened(const run_view *screen, const run_ledger_row *row);
__attribute__((warn_unused_result)) uint64_t run_screen_log_end(const run_view *screen);
__attribute__((warn_unused_result)) bool run_screen_reads_log(const run_view *screen);
__attribute__((warn_unused_result)) uint64_t run_screen_followed(const run_view *screen);
__attribute__((warn_unused_result)) uint32_t run_screen_age(int64_t now_us, const run_issues_book *issues);
__attribute__((warn_unused_result)) clockwake_need run_screen_fresh_need(void);
__attribute__((warn_unused_result)) clockwake_need run_screen_age_need(int64_t now_us, const run_issues_book *issues);

#endif
