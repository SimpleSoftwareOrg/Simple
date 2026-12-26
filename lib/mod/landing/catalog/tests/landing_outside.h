#ifndef LIB_MOD_LANDING_CATALOG_TESTS_LANDING_OUTSIDE_H
#define LIB_MOD_LANDING_CATALOG_TESTS_LANDING_OUTSIDE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/mod/landing/catalog/landing_catalog.h"
#include "lib/rt/evcontract/evcontract.h"

enum { LANDING_OUTSIDE_OPENED = 64, LANDING_OUTSIDE_LANDINGS = 32 };

typedef struct landing_outside_opened {
    uint32_t attempt;
    uint32_t changes;
    landing_opened_row rows[LANDING_STACK_MOST];
} landing_outside_opened;

typedef struct landing_outside {
    uint32_t opened_count;
    uint32_t good;
    uint32_t before;
    uint32_t doubted;
    landing_outside_opened opened[LANDING_OUTSIDE_OPENED];
    uint32_t attempts[LANDING_OUTSIDE_LANDINGS];
} landing_outside;

void landing_outside_begin(landing_outside *seen);
void landing_outside_record(landing_outside *seen, const ev_entry *entry, ev_bytes payload);
void landing_outside_landing(const landing_outside *seen, uint32_t landing, core_buf_t *into);
void landing_outside_good(const landing_outside *seen, core_buf_t *into);

#endif
