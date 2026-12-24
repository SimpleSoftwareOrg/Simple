#ifndef TOOLS_HWMETER_HWSTORE_H
#define TOOLS_HWMETER_HWSTORE_H

#include "tools/hwmeter/hwkeep.h"
#include "tools/hwmeter/hwprint.h"

typedef struct hwstore {
    bool (*open_folder)(void *ctx, const char *path, ports_kfs_t *folder);
    void *ctx;
    hwkeep keep;
} hwstore;

int hwstore_main(int count, char **arguments, hwloop *loop, hwstore *store);

#endif
