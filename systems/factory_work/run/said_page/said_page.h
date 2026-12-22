#ifndef SYSTEMS_FACTORY_WORK_RUN_SAID_PAGE_SAID_PAGE_H
#define SYSTEMS_FACTORY_WORK_RUN_SAID_PAGE_SAID_PAGE_H

#include <stdbool.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "systems/factory_work/run/page_rows/page_rows.h"
#include "systems/factory_work/run/report/report.h"

typedef struct said_page_room {
    report agent;
    report_reader reader;
} said_page_room;

typedef struct said_page_from {
    core_str_t said;
    core_str_t report;
    said_page_room *room;
    bool reading;
} said_page_from;

page_got said_page_write(core_buf_t *into, const said_page_from *from, const page_ask *ask);

#endif
