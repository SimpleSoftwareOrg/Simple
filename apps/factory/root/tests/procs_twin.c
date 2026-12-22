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

bool procs_twin_use(simproc *world, simclock_t *clock) {
    factory_procs_ports ports = {.sys = simproc_table(), .sys_ctx = world, .scan = simproc_scan,
                                 .dirs = {.open_dir = twin_open, .close_dir = twin_close, .ctx = NULL}};
    if (!simproc_init(world, simclock_port(clock), PROCS_TWIN_SEED)) return false;
    factory_procs_use(&ports);
    return true;
}
