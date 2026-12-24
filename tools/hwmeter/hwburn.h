#ifndef TOOLS_HWMETER_HWBURN_H
#define TOOLS_HWMETER_HWBURN_H

#include <stddef.h>

#include "tools/hwmeter/hwjudge.h"
#include "tools/hwmeter/hwloop.h"

enum { HWBURN_MIB = 1048576, HWBURN_CPU_MAX = 1000, HWBURN_MIB_MAX = 512 };

typedef struct hwburn {
    const hwloop_ops *ops;
    void *ctx;
    uint8_t *memory;
    size_t memory_size;
    const char *path;
    int64_t hold_ms;
    bool (*write)(void *file, const void *bytes, size_t count, uint64_t offset);
    void *file;
} hwburn;

bool hwburn_run(const hwburn *burn, hwtruth_kind kind, uint64_t amount, hwtruth *truth);

#endif
