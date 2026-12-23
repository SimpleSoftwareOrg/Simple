#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_ISSUES_RUN_ISSUES_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_ISSUES_RUN_ISSUES_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/mod/proc/catalog/proc_catalog.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/factory_work/run/catalog/run_catalog.h"
#include "systems/factory_work/run/listing/listing.h"

enum { RUN_ISSUES_STEP_WALL_MS = 120000, RUN_ISSUES_STREAMS = 3, RUN_ISSUES_BOOK_BYTES = 8232, RUN_ISSUES_BOOK_RESERVED = 6 };

typedef struct run_issues_book {
    uint64_t step_id;
    int64_t at_us;
    uint32_t count;
    uint32_t text_bytes;
    uint8_t asking;
    uint8_t reason;
    uint8_t reserved[RUN_ISSUES_BOOK_RESERVED];
    int64_t moved_us;
    char text[RUN_ISSUES_TEXT_MAX];
} run_issues_book;

typedef struct run_issues_state {
    run_issues_book book;
} run_issues_state;

typedef struct run_issues_room {
    listing_list list;
} run_issues_room;

_Static_assert(sizeof(run_issues_book) == RUN_ISSUES_BOOK_BYTES, "run.issues is 8,224 bytes");
_Static_assert(RUN_ISSUES_TEXT_MAX == LISTING_TEXT_MAX, "the catalog and the helper agree on the list's size");

extern const ev_module run_issues_module;
extern const char run_issues_program[];
extern const char run_issues_dir[];

bool run_issues_mine(const run_issues_book *book, uint64_t step_id);
core_str_t run_issues_text(const run_issues_book *book);

#endif
