#ifndef SYSTEMS_FACTORY_WORK_RUN_REPORT_SRC_REPORT_DONE_H
#define SYSTEMS_FACTORY_WORK_RUN_REPORT_SRC_REPORT_DONE_H

#include <stdint.h>

#include "lib/base/core/str.h"
#include "systems/factory_work/run/report/report.h"

unsigned char report_plain(unsigned char letter);
uint32_t report_words(char *into, uint32_t cap, core_str_t text);
void report_done_keep(report_reader *reader, uint32_t answer, report *into);

#endif
