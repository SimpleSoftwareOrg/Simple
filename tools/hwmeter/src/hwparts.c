#include "tools/hwmeter/hwparts.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

static int64_t hwparts_smaller(int64_t left, int64_t right) {
    return left < right ? left : right;
}

bool hwparts_grown(uint64_t before, uint64_t after, uint64_t *growth) {
    if (growth == NULL || after < before) {
        return false;
    }
    *growth = after - before;
    return true;
}

uint32_t hwparts_grown32(uint32_t before, uint32_t after) {
    return after - before;
}

int64_t hwparts_room(int64_t limit, int64_t use) {
    if (limit < 0 || use < 0) {
        return HWLINE_UNKNOWN;
    }
    return use < limit ? limit - use : 0;
}

static bool hwparts_smallest(const hwparts_level *levels, uint32_t count, hwparts *parts) {
    if (levels == NULL || count == 0u) {
        return false;
    }
    parts->size = INT64_MAX;
    parts->free = INT64_MAX;
    for (uint32_t index = 0; index < count; index++) {
        if (levels[index].limit < 0 || levels[index].room < 0) {
            return false;
        }
        parts->size = hwparts_smaller(parts->size, levels[index].limit);
        parts->free = hwparts_smaller(parts->free, levels[index].room);
    }
    return true;
}

static void hwparts_fit(hwparts *parts) {
    int64_t ours = parts->ours < 0 ? 0 : hwparts_smaller(parts->ours, parts->size);
    int64_t left = hwparts_smaller(parts->free, parts->size - ours);
    parts->bent = ours < parts->ours || left < parts->free;
    parts->free = left;
    if (parts->ours >= 0) {
        parts->ours = ours;
        parts->others = parts->size - ours - left;
    }
}

bool hwparts_split(const hwparts_level *levels, uint32_t count, int64_t ours, hwparts *out) {
    static const hwparts unknown = {HWLINE_UNKNOWN, HWLINE_UNKNOWN, HWLINE_UNKNOWN, HWLINE_UNKNOWN, false};
    hwparts parts = unknown;
    if (out == NULL) {
        return false;
    }
    *out = unknown;
    if (!hwparts_smallest(levels, count, &parts)) {
        return false;
    }
    parts.ours = ours < 0 ? HWLINE_UNKNOWN : ours;
    hwparts_fit(&parts);
    *out = parts;
    return true;
}
