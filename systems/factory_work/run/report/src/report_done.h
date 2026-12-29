#ifndef SYSTEMS_FACTORY_WORK_RUN_REPORT_SRC_REPORT_DONE_H
#define SYSTEMS_FACTORY_WORK_RUN_REPORT_SRC_REPORT_DONE_H

#include <stdint.h>

#include "lib/base/core/str.h"
#include "systems/factory_work/run/report/report.h"

__attribute__((warn_unused_result)) unsigned char report_plain(unsigned char letter);
__attribute__((warn_unused_result)) uint32_t report_words(char *into, uint32_t cap, core_str_t text);
void report_done_keep(report_reader *reader, uint32_t answer, report *into);

#endif
