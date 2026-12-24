#ifndef TOOLS_HWMETER_HWSYS_H
#define TOOLS_HWMETER_HWSYS_H

#include "lib/base/ports/ports.h"
#include "tools/hwmeter/hwloop.h"
#include "tools/hwmeter/hwread.h"

extern const hwread_ops hwsys_reading;
extern const hwloop_ops hwsys_running;

bool hwsys_catch_stop(void);
bool hwsys_open_folder(void *ctx, const char *path, ports_kfs_t *folder);

#endif
