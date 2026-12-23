#include "apps/factory/root/tests/procs_twin.h"

#include <stddef.h>
#include <stdint.h>

#include "apps/factory/root/factory_procs.h"

static int64_t twin_open(void *ctx, const char *handle, size_t len) {
    (void)ctx;
    (void)handle;
    (void)len;
    return PROCS_TWIN_DIR;
}

static void twin_close(void *ctx, int64_t descriptor) {
    (void)ctx;
    (void)descriptor;
}

static uint8_t twin_kind(void *ctx, const char *path) {
    (void)ctx;
    (void)path;
    return FACTORY_PROGRAM_REGULAR;
}

static bool twin_exec(void *ctx, const char *path) {
    (void)ctx;
    (void)path;
    return true;
}

static const factory_program_sys twin_program = {.kind_of = twin_kind, .can_exec = twin_exec};

bool procs_twin_use_program(simproc *world, simclock_t *clock, const factory_program_sys *sys, void *ctx) {
    factory_procs_ports ports = {.sys = simproc_table(), .sys_ctx = world, .scan = simproc_scan,
                                 .dirs = {.open_dir = twin_open, .close_dir = twin_close, .ctx = NULL},
                                 .program_sys = sys, .program_ctx = ctx};
    if (!simproc_init(world, simclock_port(clock), PROCS_TWIN_SEED)) return false;
    factory_procs_use(&ports);
    return true;
}

bool procs_twin_use(simproc *world, simclock_t *clock) {
    return procs_twin_use_program(world, clock, NULL, NULL);
}

bool procs_twin_use_disk(simproc *world, simclock_t *clock) {
    return procs_twin_use_program(world, clock, &twin_program, NULL);
}
