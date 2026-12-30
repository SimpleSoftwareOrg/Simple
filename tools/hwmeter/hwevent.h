#ifndef TOOLS_HWMETER_HWEVENT_H
#define TOOLS_HWMETER_HWEVENT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/measureout/measureframe.h"
#include "lib/fmt/hwline/hwline.h"

typedef struct hwevent {
    measure_machine fixed;
    measure_figure figures[HWLINE_VALUES];
} hwevent;

bool hwevent_write(const hwline *line, uint32_t source, hwevent *event, measureframe_record *record);
bool hwevent_read(const measureframe_record *record, hwline *line);

#endif
