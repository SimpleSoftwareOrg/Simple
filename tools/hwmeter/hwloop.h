#ifndef TOOLS_HWMETER_HWLOOP_H
#define TOOLS_HWMETER_HWLOOP_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/fmt/hwline/hwline.h"
#include "tools/hwmeter/hwdisk.h"
#include "tools/hwmeter/hwheat.h"
#include "tools/hwmeter/hwnet.h"
#include "tools/hwmeter/hwread.h"

enum { HWLOOP_PACE_MS = 1000 };

typedef struct hwloop_now {
    int64_t steady_ms;
    int64_t utc_ms;
    int64_t self_us;
} hwloop_now;

typedef struct hwloop_ops {
    bool (*now)(void *ctx, hwloop_now *now);
    bool (*wait_until)(void *ctx, int64_t steady_ms);
    bool (*write)(void *ctx, core_str_t text);
    bool (*complain)(void *ctx, core_str_t text);
    bool (*stopping)(void *ctx);
} hwloop_ops;

typedef struct hwloop_sink {
    bool (*take)(void *ctx, hwline *line);
    void *ctx;
} hwloop_sink;

typedef struct hwloop_look {
    hwloop_now now;
    hwshot shot;
    hwdisk_shot disks;
    hwnet_shot cards;
} hwloop_look;

typedef struct hwloop {
    const hwloop_ops *ops;
    void *ctx;
    hwread reader;
    hwlevel_set set;
    hwdisk_folders folders;
    hwheat heat;
    hwloop_look looks[2];
    hwline line;
    int64_t looked_ms;
    int64_t folders_second;
    int64_t pace_ms;
    char text[HWLINE_LONGEST];
} hwloop;

bool hwloop_run(hwloop *loop, uint64_t seconds, const hwloop_sink *sink);

#endif
