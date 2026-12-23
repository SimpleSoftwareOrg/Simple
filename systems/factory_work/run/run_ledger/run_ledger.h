#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_LEDGER_RUN_LEDGER_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_LEDGER_RUN_LEDGER_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/factory_work/run/catalog/run_catalog.h"
#include "systems/factory_work/run/run_book/run_book.h"
#include "systems/factory_work/run/run_names/run_names.h"

typedef struct run_ledger_state {
    run_ledger_book book;
} run_ledger_state;

_Static_assert(sizeof(run_ledger_state) == RUN_LEDGER_BOOK_BYTES, "the run ledger state is 31,768 bytes");

extern const ev_module run_ledger_module;

#endif
