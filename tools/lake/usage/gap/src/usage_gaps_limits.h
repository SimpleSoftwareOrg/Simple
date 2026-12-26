#ifndef TOOLS_LAKE_USAGE_GAP_SRC_USAGE_GAPS_LIMITS_H
#define TOOLS_LAKE_USAGE_GAP_SRC_USAGE_GAPS_LIMITS_H

#include "lib/base/core/str.h"
#include "tools/lake/usage/gap/usage_gap.h"

usage_gaps_rc usage_gaps_limit(usage_gaps *gaps, core_str_t line);
usage_gaps_rc usage_gaps_end(usage_gaps *gaps);

#endif
