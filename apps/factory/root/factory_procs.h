#ifndef APPS_FACTORY_ROOT_FACTORY_PROCS_H
#define APPS_FACTORY_ROOT_FACTORY_PROCS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "apps/factory/app/factory_programs.h"
#include "apps/factory/projects/projects.h"
#include "apps/factory/root/factory_dirs.h"
#include "apps/factory/root/factory_program.h"
#include "lib/base/ports/ports.h"
#include "lib/drv/proc/proc.h"
#include "lib/drv/rootserve/rootserve.h"

enum {
    FACTORY_PROCS_SLOT = 8,
    FACTORY_KEY_BYTES = 16,
    FACTORY_KEY_MODE = 0600
};

typedef struct factory_procs_dirs_ops {
    int64_t (*open_dir)(void *ctx, const char *handle, size_t len);
    void (*close_dir)(void *ctx, int64_t descriptor);
} factory_procs_dirs_ops;

typedef struct factory_procs_ports {
    const pproc_sys_t *sys;
    void *sys_ctx;
    pproc_scan_fn scan;
    const factory_procs_dirs_ops *dirs_ops;
    void *dirs_ctx;
    const factory_program_sys *program_sys;
    void *program_ctx;
} factory_procs_ports;

typedef struct factory_procs_made {
    const factory_programs *programs;
    const projects_list *projects;
    const factory_dirs *dirs;
} factory_procs_made;

__attribute__((warn_unused_result)) root_driver_spec factory_procs_row(void);
__attribute__((warn_unused_result)) factory_procs_made factory_procs_view(void);
void factory_procs_use(const factory_procs_ports *ports);
__attribute__((warn_unused_result)) bool factory_procs_key(char *key, ports_kfs_t data, ports_random_t source);
__attribute__((warn_unused_result)) uint8_t factory_procs_disk_watch(void);

#endif
