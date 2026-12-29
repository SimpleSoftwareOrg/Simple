#ifndef APPS_FACTORY_ROOT_FACTORY_DIRS_H
#define APPS_FACTORY_ROOT_FACTORY_DIRS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "apps/factory/keyfiles/factory_leaks.h"
#include "apps/factory/keyfiles/factory_model.h"
#include "lib/drv/rootserve/rootserve.h"
#include "lib/io/posix_fs/posix_fs.h"
#include "lib/mod/proc/catalog/proc_catalog.h"

enum {
    FACTORY_DIRS_MODE = 0700,
    FACTORY_DIRS_FAILED = -1,
    FACTORY_DIRS_JOINS = 8,
    FACTORY_DIRS_SUFFIX = 32,
    FACTORY_DIRS_NAME = ROOT_PATH_BYTES + PROC_CWD_BYTES_MAX + FACTORY_DIRS_JOINS,
    FACTORY_DIRS_PATH = FACTORY_DIRS_NAME + FACTORY_DIRS_SUFFIX
};

typedef struct factory_dirs {
    const posix_fs_sys_t *sys;
    void *sys_ctx;
    const char *root;
    const char *key;
    const char *toolchains;
    bool login;
    bool other_tools;
    const char *scan;
    factory_model_port model;
    factory_model_scratch scratch;
    char path[FACTORY_DIRS_PATH];
} factory_dirs;

__attribute__((warn_unused_result)) const char *factory_dirs_refusal(factory_dirs *dirs);
__attribute__((warn_unused_result)) int64_t factory_dirs_open(void *ctx, const char *handle, size_t len);
void factory_dirs_close(void *ctx, int64_t descriptor);

#endif
