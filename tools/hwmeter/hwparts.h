#ifndef TOOLS_HWMETER_HWPARTS_H
#define TOOLS_HWMETER_HWPARTS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/fmt/hwline/hwline.h"

typedef struct hwparts_level {
    int64_t limit;
    int64_t room;
} hwparts_level;

typedef struct hwparts {
    int64_t size;
    int64_t ours;
    int64_t others;
    int64_t free;
    bool bent;
} hwparts;

bool hwparts_grown(uint64_t before, uint64_t after, uint64_t *growth);
uint32_t hwparts_grown32(uint32_t before, uint32_t after);
int64_t hwparts_room(int64_t limit, int64_t use);
bool hwparts_split(const hwparts_level *levels, uint32_t count, int64_t ours, hwparts *out);

#endif
