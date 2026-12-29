#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_BOOK_RUN_BOOK_ISSUES_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_BOOK_RUN_BOOK_ISSUES_H

#include <stdint.h>

#include "lib/base/core/str.h"
#include "systems/factory_work/run/catalog/run_catalog.h"
#include "systems/factory_work/run/listing/listing.h"

enum { RUN_ISSUES_BOOK_BYTES = 8232, RUN_ISSUES_BOOK_RESERVED = 6 };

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

_Static_assert(sizeof(run_issues_book) == RUN_ISSUES_BOOK_BYTES, "run.issues is 8,224 bytes");

__attribute__((warn_unused_result)) core_str_t run_issues_text(const run_issues_book *book);

#endif
