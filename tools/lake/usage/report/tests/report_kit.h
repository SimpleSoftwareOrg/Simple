#ifndef TOOLS_LAKE_USAGE_REPORT_TESTS_REPORT_KIT_H
#define TOOLS_LAKE_USAGE_REPORT_TESTS_REPORT_KIT_H

#include <stdbool.h>

#include "lib/sim/simfs/simfs.h"
#include "tools/lake/usage/report/usage_report.h"

enum { REPORT_KIT_GROUPS = 32 };

bool report_kit_start(const char *prices);
usage_report *report_kit_now(void);
simfs_t *report_kit_state(void);
bool report_kit_put(const char *name, const char *text);
const char *report_kit_table(void);

#endif
