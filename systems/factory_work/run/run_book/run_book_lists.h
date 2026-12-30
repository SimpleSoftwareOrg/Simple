#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_BOOK_RUN_BOOK_LISTS_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_BOOK_RUN_BOOK_LISTS_H

#include <stdint.h>

#include "systems/factory_work/run/run_book/run_book_issues.h"

enum { RUN_LISTS_SLOTS = 4, RUN_LISTS_TABLE_BYTES = 33120 };

typedef struct run_lists_slot {
    uint64_t asked_seq;
    uint32_t project;
    uint32_t output_bytes;
    uint8_t output[RUN_LIST_CHECK_HASH_BYTES];
    run_issues_book book;
} run_lists_slot;

typedef struct run_lists_table {
    run_lists_slot slots[RUN_LISTS_SLOTS];
} run_lists_table;

_Static_assert(sizeof(run_lists_table) == RUN_LISTS_TABLE_BYTES, "run.lists is 33,120 bytes");

__attribute__((warn_unused_result)) const run_issues_book *run_lists_of(const run_lists_table *table, uint32_t project);

#endif
