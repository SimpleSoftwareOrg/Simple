#ifndef APPS_FACTORY_LOOP_BOOK_LOOPPICK_H
#define APPS_FACTORY_LOOP_BOOK_LOOPPICK_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/factory/loop/book/loopbook.h"
#include "apps/factory/loop/issue/loopconf.h"
#include "apps/factory/loop/issue/loopgithub.h"
#include "apps/factory/loop/read/loopread.h"
#include "lib/base/core/buf.h"

enum { LOOPPICK_VERDICTS = 8, LOOPPICK_NAMED = 12 };

typedef struct looppick_view {
    const loopconf *conf;
    const loopconf_order *order;
    const loopread_rows *rows;
    core_str_t hold;
    int64_t now;
    int64_t disk_gb;
    int64_t memory_gb;
    int64_t full_until;
    uint32_t at_work;
} looppick_view;

typedef struct looppick_old {
    loopbook_run *run;
    bool needs_a_closed_issue;
} looppick_old;

typedef struct looppick_list {
    int64_t issue[LOOPCONF_ORDER + LOOPBOOK_WORDS + 1];
    uint32_t count;
} looppick_list;

typedef struct looppick_verdict {
    core_str_t digest;
    core_str_t word;
    core_str_t note;
    core_str_t reader;
    bool closes;
    bool person;
} looppick_verdict;

typedef struct looppick_verdicts {
    looppick_verdict verdict[LOOPPICK_VERDICTS];
    uint32_t count;
} looppick_verdicts;

typedef enum looppick_answer { LOOPPICK_WAIT = 0, LOOPPICK_OTHER, LOOPPICK_NO, LOOPPICK_YES } looppick_answer;

typedef enum looppick_step {
    LOOPPICK_STAY = 0,
    LOOPPICK_DONE,
    LOOPPICK_PERSON,
    LOOPPICK_MOVED,
    LOOPPICK_CONFLICT,
    LOOPPICK_RERUN,
    LOOPPICK_RED,
    LOOPPICK_QUEUE
} looppick_step;

__attribute__((warn_unused_result)) bool looppick_may_start(const looppick_view *view, const loopbook *book, core_buf_t *why);
__attribute__((warn_unused_result)) bool looppick_may_land(const loopconf *conf, core_str_t local, core_str_t deploy, core_buf_t *why);
void looppick_next(const looppick_view *view, loopbook *book, looppick_list *list);
__attribute__((warn_unused_result)) bool looppick_old_run(const looppick_view *view, loopbook *book, looppick_old *old);
__attribute__((warn_unused_result)) looppick_answer looppick_verdict_step(const loopbook_ticket *ticket, const looppick_verdicts *verdicts);
__attribute__((warn_unused_result)) looppick_step looppick_pull_step(const loopbook_ticket *ticket, const loopgithub_pull *pull, int64_t reruns, int64_t now);

#endif
