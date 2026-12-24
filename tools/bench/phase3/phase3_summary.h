#ifndef TOOLS_BENCH_PHASE3_PHASE3_SUMMARY_H
#define TOOLS_BENCH_PHASE3_PHASE3_SUMMARY_H

#include <stdbool.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum { PHASE3_SUMMARY_BYTES = 262144 };

bool phase3_summary(core_str_t file, core_buf_t *out);

#endif
