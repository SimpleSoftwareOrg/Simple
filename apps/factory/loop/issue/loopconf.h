#ifndef APPS_FACTORY_LOOP_ISSUE_LOOPCONF_H
#define APPS_FACTORY_LOOP_ISSUE_LOOPCONF_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/str.h"

enum { LOOPCONF_READING_MINUTES = 20, LOOPCONF_FIRST_PROJECT = 1, LOOPCONF_OLD_RUN_HOURS = 3, LOOPCONF_OLD_RUN_DISK = 75, LOOPCONF_CHECK_MINUTES = 20 };
enum { LOOPCONF_WORDS = 256, LOOPCONF_QUIET = 64, LOOPCONF_ORDER = 1024, LOOPCONF_STARTS_MOST = 1000 };

typedef struct loopconf_words {
    core_str_t word[LOOPCONF_WORDS];
    uint32_t count;
} loopconf_words;

typedef struct loopconf_time {
    core_str_t begin;
    core_str_t end;
} loopconf_time;

typedef enum loopconf_path {
    LOOPCONF_FACTORY_CALL = 0,
    LOOPCONF_FACTORY_DIR,
    LOOPCONF_BLOBS,
    LOOPCONF_GH,
    LOOPCONF_REPO,
    LOOPCONF_LABEL,
    LOOPCONF_REQUIRED,
    LOOPCONF_DISK,
    LOOPCONF_WORK,
    LOOPCONF_MIRROR,
    LOOPCONF_GUARD,
    LOOPCONF_GUARD_LIST,
    LOOPCONF_TEXTS
} loopconf_path;

typedef enum loopconf_number {
    LOOPCONF_SINCE = 0,
    LOOPCONF_MINUTES,
    LOOPCONF_RUNS_AT_ONCE,
    LOOPCONF_STARTS_A_DAY,
    LOOPCONF_OPEN_AT_ONCE,
    LOOPCONF_TRIES,
    LOOPCONF_RERUNS,
    LOOPCONF_DISK_FLOOR,
    LOOPCONF_MEMORY_FLOOR,
    LOOPCONF_PAUSE,
    LOOPCONF_PULL_PAUSE,
    LOOPCONF_NUMBERS
} loopconf_number;

typedef struct loopconf {
    core_str_t text[LOOPCONF_TEXTS];
    int64_t number[LOOPCONF_NUMBERS];
    core_str_t deploy;
    core_str_t runs;
    core_str_t docker;
    core_str_t check_image;
    core_str_t check_tools;
    core_str_t gate_mirror;
    int64_t check_minutes;
    int64_t reading_minutes;
    int64_t project;
    int64_t unread_at_once;
    int64_t old_run_hours;
    int64_t old_run_disk_gb;
    bool read_beside_check;
    loopconf_words authors;
    loopconf_words never_labels;
    loopconf_words judges;
    loopconf_time quiet[LOOPCONF_QUIET];
    uint32_t quiet_count;
} loopconf;

typedef struct loopconf_ticket {
    int64_t issue;
    core_str_t why;
} loopconf_ticket;

typedef struct loopconf_order {
    loopconf_ticket ticket[LOOPCONF_ORDER];
    uint32_t count;
} loopconf_order;

__attribute__((warn_unused_result)) bool loopconf_read(core_arena_t *arena, core_str_t text, loopconf *conf);
__attribute__((warn_unused_result)) bool loopconf_read_order(core_arena_t *arena, core_str_t text, loopconf_order *order);
__attribute__((warn_unused_result)) bool loopconf_in_order(const loopconf_order *order, int64_t issue);
__attribute__((warn_unused_result)) bool loopconf_has(const loopconf_words *words, core_str_t word);

#endif
