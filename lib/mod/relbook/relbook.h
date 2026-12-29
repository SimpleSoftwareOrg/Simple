#ifndef LIB_MOD_RELBOOK_RELBOOK_H
#define LIB_MOD_RELBOOK_RELBOOK_H

#include <stddef.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clockwake.h"
#include "lib/mod/relbook/catalog/relbook_book.h"
#include "lib/rt/evdecl/evdecl.h"

typedef struct relbook_table {
    relplan_names figures;
    relplan_names properties;
} relbook_table;

typedef struct relbook_clock {
    uint32_t wake_s;
    uint32_t reserved;
} relbook_clock;

typedef struct relbook_state {
    relbook_table table;
    relbook_book book;
    relbook_clock clock;
} relbook_state;

_Static_assert(offsetof(relbook_state, book) == sizeof(relbook_table), "the book follows the table");
_Static_assert(offsetof(relbook_state, clock) == sizeof(relbook_table) + sizeof(relbook_book), "the clock follows the book");

extern const ev_module relbook_module;
extern const clockwake_probe relbook_clock_probe;

__attribute__((warn_unused_result)) clockwake_need relbook_need(const relbook_book *book, int64_t time_us);
__attribute__((warn_unused_result)) clockwake_need relbook_need_view(const ev_view *view, int64_t time_us);

#endif
