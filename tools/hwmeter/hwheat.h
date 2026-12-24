#ifndef TOOLS_HWMETER_HWHEAT_H
#define TOOLS_HWMETER_HWHEAT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/fmt/hwline/hwline.h"
#include "tools/hwmeter/hwdisk.h"
#include "tools/hwmeter/hwread.h"

typedef struct hwheat {
    int64_t read_ms;
    bool started;
    uint32_t cpu_sensors;
    uint32_t disk_sensor[HWDISK_FOLDERS];
    int64_t cpu;
    int64_t disk[HWDISK_FOLDERS];
} hwheat;

void hwheat_read(hwread *reader, const hwdisk_shot *disks, int64_t steady_ms, hwheat *heat);
void hwheat_fill(const hwheat *heat, hwline *line);

#endif
