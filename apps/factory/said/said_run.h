#ifndef APPS_FACTORY_SAID_SAID_RUN_H
#define APPS_FACTORY_SAID_SAID_RUN_H

#include <stdbool.h>

#include "lib/base/core/buf.h"

typedef struct said_paths {
    const char *key_file;
    const char *store;
    const char *list;
} said_paths;

__attribute__((warn_unused_result)) bool said_run(const said_paths *paths, core_buf_t *into);

#endif
