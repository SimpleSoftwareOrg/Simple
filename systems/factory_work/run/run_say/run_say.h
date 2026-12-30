#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_SAY_RUN_SAY_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_SAY_RUN_SAY_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/fmt/jw/jw.h"
#include "lib/mod/project/catalog/project_book.h"
#include "systems/factory_work/run/disk_words/disk_words.h"
#include "systems/factory_work/run/run_book/run_book.h"
#include "systems/factory_work/run/run_book/run_book_issues.h"
#include "systems/factory_work/run/run_book/run_book_screen.h"
#include "systems/factory_work/run/run_words/run_words.h"

enum {
    RUN_SCREEN_ISSUES_MAX = 20, RUN_SCREEN_ISSUES_FEW = 12, RUN_SCREEN_EARLIER_MAX = 5,
    RUN_SCREEN_TITLE_MAX = 80, RUN_SCREEN_TITLE_FEW = 40, RUN_SCREEN_PATH_MAX = 48, RUN_SCREEN_HOME_MAX = 40
};

typedef struct run_screen_sight {
    const run_view *screen;
    const run_ledger_book *ledger;
    const run_issues_book *issues;
    const disk_words_view *disk;
    const project_book *projects;
    const char *front;
} run_screen_sight;

__attribute__((warn_unused_result)) const run_ledger_row *run_screen_row(const run_screen_sight *sight);
__attribute__((warn_unused_result)) uint32_t run_screen_earlier(const run_screen_sight *sight);
__attribute__((warn_unused_result)) uint32_t run_screen_issues_shown(const run_screen_sight *sight);
__attribute__((warn_unused_result)) bool run_screen_stopping(const run_screen_sight *sight);
void run_screen_say_run(core_buf_t *into, const run_screen_sight *sight);
void run_screen_say_phase(core_buf_t *into, const run_screen_sight *sight);
void run_screen_say_time(core_buf_t *into, const run_screen_sight *sight);
void run_screen_say_facts(core_buf_t *into, const run_screen_sight *sight);
void run_screen_say_spent(core_buf_t *into, const run_screen_sight *sight);
__attribute__((warn_unused_result)) bool run_screen_say_not_started(core_buf_t *into, const run_ledger_book *ledger, const run_ledger_row *row);
__attribute__((warn_unused_result)) const char *run_screen_cut_off_press(const run_ledger_book *ledger, const run_ledger_row *row);
void run_screen_say_why(core_buf_t *into, const run_screen_sight *sight);
__attribute__((warn_unused_result)) bool run_screen_says_again(const run_screen_sight *sight);
void run_screen_say_answer(core_buf_t *into, const run_screen_sight *sight);
void run_screen_say_listing(core_buf_t *into, const run_screen_sight *sight);
void run_screen_say_result(core_buf_t *into, const run_screen_sight *sight);
void run_screen_say_pull(core_buf_t *into, const run_screen_sight *sight);
void run_screen_put_path(core_buf_t *into, core_str_t path);
void run_screen_say_file(core_buf_t *into, core_str_t row);
void run_screen_say_title(core_buf_t *into, core_str_t title);
void run_screen_say_earlier(core_buf_t *into, const run_screen_sight *sight, const run_ledger_row *row);
__attribute__((warn_unused_result)) bool run_screen_unpublished(const run_ledger_row *row);
void run_screen_say_unpublished(core_buf_t *into, const run_ledger_row *row);
void run_screen_put_state(core_buf_t *into, const run_ledger_row *row);
__attribute__((warn_unused_result)) const char *run_screen_unfinished_words(const run_ledger_row *row);
__attribute__((warn_unused_result)) bool run_screen_full(const run_screen_sight *sight);
void run_screen_say_other(core_buf_t *into, const run_screen_sight *sight, const run_ledger_row *row);
void run_screen_put_project(core_buf_t *into, const run_screen_sight *sight, const run_ledger_row *row);
void run_screen_say_log_title(core_buf_t *into, const run_screen_sight *sight, uint64_t run_id, const run_ledger_row *row);
void run_screen_say_log_facts(core_buf_t *into, const run_screen_sight *sight, const run_ledger_row *row);
__attribute__((warn_unused_result)) bool run_screen_log_noted(const run_screen_sight *sight, const run_ledger_row *row);
void run_screen_say_log_note(core_buf_t *into, const run_screen_sight *sight, const run_ledger_row *row);
void run_screen_say_stop_label(core_buf_t *into, const run_screen_sight *sight);

#endif
