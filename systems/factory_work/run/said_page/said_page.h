#ifndef SYSTEMS_FACTORY_WORK_RUN_SAID_PAGE_SAID_PAGE_H
#define SYSTEMS_FACTORY_WORK_RUN_SAID_PAGE_SAID_PAGE_H

#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "systems/factory_work/run/page_rows/page_rows.h"
#include "systems/factory_work/run/report/report.h"

enum { SAID_PAGE_READING = 1, SAID_PAGE_READ = 5 };

enum { SAID_PAGE_CLAIMS_ALONE = 0, SAID_PAGE_CLAIMS_NEXT = 1, SAID_PAGE_CLAIMS_PULL = 2 };

typedef struct said_page_room {
    report agent;
    report_reader reader;
} said_page_room;

typedef struct said_page_from {
    core_str_t said;
    core_str_t report;
    said_page_room *room;
    uint8_t status;
    uint8_t claims;
} said_page_from;

__attribute__((warn_unused_result)) page_got said_page_write(core_buf_t *into, const said_page_from *from, const page_ask *ask);

#endif
