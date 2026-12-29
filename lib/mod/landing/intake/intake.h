#ifndef LIB_MOD_LANDING_INTAKE_INTAKE_H
#define LIB_MOD_LANDING_INTAKE_INTAKE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clockwake.h"
#include "lib/mod/landing/catalog/landing_catalog.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/view/landing/landing_seats.h"

enum { INTAKE_WAIT_LEAST_S = 10, INTAKE_WAIT_MOST_S = 600, INTAKE_TRIAL_MOST_S = 3000 };

enum {
    INTAKE_BIND_BROUGHT = 0,
    INTAKE_BIND_OFFERED,
    INTAKE_BIND_AGREED,
    INTAKE_BIND_NOT_AGREED,
    INTAKE_BIND_WISHED,
    INTAKE_BIND_ANSWERED,
    INTAKE_BIND_JOINED,
    INTAKE_BIND_HELD,
    INTAKE_BIND_LEFT,
    INTAKE_BIND_FIT_WANTED,
    INTAKE_BIND_FITTED,
    INTAKE_BIND_OPENED,
    INTAKE_BIND_SAID,
    INTAKE_BIND_LANDED,
    INTAKE_BIND_MOVED_OUTSIDE,
    INTAKE_BIND_DOOR,
    INTAKE_BIND_CLOCK_TICK,
    INTAKE_BIND_CLOCK_WAKE,
    INTAKE_BIND_COUNT
};

typedef struct intake_state {
    intake_book book;
} intake_state;

typedef struct intake_scratch {
    intake_book after;
} intake_scratch;

extern const ev_module intake_module;
extern const clockwake_probe intake_clock_probe;

__attribute__((warn_unused_result)) uint32_t intake_on_the_way(const intake_book *book);
__attribute__((warn_unused_result)) clockwake_need intake_need(const intake_book *book, int64_t time_us);

#endif
