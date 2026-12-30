#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_ISSUES_RUN_ISSUES_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_ISSUES_RUN_ISSUES_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/mod/proc/catalog/proc_catalog.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/factory_work/run/catalog/run_catalog.h"
#include "systems/factory_work/run/listing/listing.h"
#include "systems/factory_work/run/run_book/run_book_issues.h"
#include "systems/factory_work/run/run_book/run_book_lists.h"

enum { RUN_ISSUES_STEP_WALL_MS = 120000, RUN_ISSUES_STREAMS = 3 };

typedef struct run_issues_state {
    run_issues_book book;
    run_lists_table lists;
} run_issues_state;

typedef struct run_issues_room {
    listing_list list;
} run_issues_room;

_Static_assert(RUN_ISSUES_TEXT_MAX == LISTING_TEXT_MAX, "the catalog and the helper agree on the list's size");

extern const ev_module run_issues_module;
extern const char run_issues_program[];
extern const char run_issues_dir[];

__attribute__((warn_unused_result)) bool run_issues_mine(const run_issues_book *book, uint64_t step_id);

#endif
