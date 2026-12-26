#ifndef TOOLS_LAKE_STRAYWORK_STRAYWORK_H
#define TOOLS_LAKE_STRAYWORK_STRAYWORK_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/ports/ports.h"
#include "tools/hwmeter/hwloop.h"
#include "tools/lake/straywork/straykeep.h"
#include "tools/lake/straywork/straylist.h"
#include "tools/lake/straywork/straylook.h"

enum { STRAYWORK_DONE = 0, STRAYWORK_BROKEN = 1, STRAYWORK_REFUSED = 2 };

typedef struct straywork {
    const hwloop_ops *ops;
    void *ctx;
    bool (*open_folder)(void *ctx, const char *path, ports_kfs_t *folder);
    void *folder_ctx;
    straylook look;
    straylist list;
    straykeep keep;
    bool opened;
    bool fresh;
} straywork;

int straywork_main(int count, char **arguments, straywork *work);

#endif
