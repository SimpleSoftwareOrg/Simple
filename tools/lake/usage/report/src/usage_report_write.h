#ifndef TOOLS_LAKE_USAGE_REPORT_SRC_USAGE_REPORT_WRITE_H
#define TOOLS_LAKE_USAGE_REPORT_SRC_USAGE_REPORT_WRITE_H

#include <stdbool.h>

#include "lib/base/core/buf.h"
#include "tools/lake/usage/report/usage_report.h"

bool usage_report_write(const usage_report *report, core_buf_t *table);

#endif
