#ifndef APPS_FACTORY_ROOT_FACTORY_PROCS_H
#define APPS_FACTORY_ROOT_FACTORY_PROCS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/ports/ports.h"
#include "lib/drv/proc/proc.h"
#include "lib/drv/rootserve/rootserve.h"
#include "lib/io/posix_fs/posix_fs.h"

enum {
    FACTORY_PROCS_SLOT = 8,
    FACTORY_KEY_BYTES = 16,
    FACTORY_KEY_MODE = 0600,
    FACTORY_DIRS_MODE = 0700,
    FACTORY_DIRS_FAILED = -1,
    FACTORY_DIRS_PATH = ROOT_PATH_BYTES + PROC_CWD_BYTES_MAX + 2
};

typedef struct factory_procs_ports {
    const pproc_sys_t *sys;
    void *sys_ctx;
    pproc_scan_fn scan;
    procd_dirs dirs;
} factory_procs_ports;

typedef struct factory_dirs {
    const posix_fs_sys_t *sys;
    void *sys_ctx;
    const char *root;
    char path[FACTORY_DIRS_PATH];
} factory_dirs;

root_driver_spec factory_procs_row(void);
void factory_procs_use(const factory_procs_ports *ports);
bool factory_procs_key(char *key, ports_kfs_t data, ports_random_t source);
int64_t factory_dirs_open(void *ctx, const char *handle, size_t len);
void factory_dirs_close(void *ctx, int64_t descriptor);

#endif
