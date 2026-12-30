#ifndef TOOLS_HWMETER_HWSYS_H
#define TOOLS_HWMETER_HWSYS_H

#include "lib/base/ports/ports.h"
#include "tools/hwmeter/hwloop.h"
#include "tools/hwmeter/hwread.h"

extern const hwread_ops hwsys_reading;
extern const hwloop_ops hwsys_running;

bool hwsys_catch_stop(void);
bool hwsys_space(void *ctx, const char *path, hwspace *space);
bool hwsys_open_through(const char *path, int32_t *file);
bool hwsys_write_through(void *file, const void *bytes, size_t count, uint64_t offset);
bool hwsys_open_folder(void *ctx, const char *path, ports_kfs_t *folder);
int64_t hwsys_list_dirs(void *ctx, const char *path, bool (*take)(void *ctx, const char *name), void *take_ctx);

#endif
