#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_DISK_RUN_DISK_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_DISK_RUN_DISK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clockwake.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/factory_work/run/catalog/run_catalog.h"
#include "systems/factory_work/run/disk_book/disk_book.h"
#include "systems/factory_work/run/disk_words/disk_words.h"

enum {
    RUN_DISK_LOOK_BYTES = 32,
    RUN_DISK_LOOK_RESERVED = 3,
    RUN_DISK_STATE_BYTES = DISK_BOOK_BYTES + RUN_DISK_LOOK_BYTES
};

typedef struct run_disk_look {
    uint64_t step_run;
    int64_t last_read_us;
    uint32_t left_s;
    uint32_t wake_s;
    uint8_t failures;
    uint8_t watch;
    uint8_t found;
    uint8_t fresh_left;
    uint8_t learned;
    uint8_t reserved[RUN_DISK_LOOK_RESERVED];
} run_disk_look;

typedef struct run_disk_state {
    disk_book book;
    run_disk_look look;
} run_disk_state;

_Static_assert(sizeof(run_disk_look) == RUN_DISK_LOOK_BYTES, "run_disk_look is 32 bytes");
_Static_assert(offsetof(run_disk_look, step_run) == 0, "run_disk_look.step_run at 0");
_Static_assert(offsetof(run_disk_look, last_read_us) == 8, "run_disk_look.last_read_us at 8");
_Static_assert(offsetof(run_disk_look, left_s) == 16, "run_disk_look.left_s at 16");
_Static_assert(offsetof(run_disk_look, wake_s) == 20, "run_disk_look.wake_s at 20");
_Static_assert(offsetof(run_disk_look, failures) == 24, "run_disk_look.failures at 24");
_Static_assert(offsetof(run_disk_look, watch) == 25, "run_disk_look.watch at 25");
_Static_assert(offsetof(run_disk_look, found) == 26, "run_disk_look.found at 26");
_Static_assert(offsetof(run_disk_look, fresh_left) == 27, "run_disk_look.fresh_left at 27");
_Static_assert(offsetof(run_disk_look, learned) == 28, "run_disk_look.learned at 28");
_Static_assert(offsetof(run_disk_look, reserved) == 29, "run_disk_look.reserved at 29");
_Static_assert(sizeof(run_disk_state) == RUN_DISK_STATE_BYTES, "run_disk_state is 35952 bytes");
_Static_assert(offsetof(run_disk_state, book) == 0, "run_disk_state.book at 0");
_Static_assert(offsetof(run_disk_state, look) == DISK_BOOK_BYTES, "run_disk_state.look after book");

extern const ev_module run_disk_module;
extern const clockwake_probe run_disk_clock_probe;

__attribute__((warn_unused_result)) clockwake_need run_disk_need(const run_disk_state *state);
__attribute__((warn_unused_result)) disk_words_view run_disk_view(const run_disk_state *state, int64_t now_us);

#endif
