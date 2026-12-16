#ifndef TOOLS_BENCH_PERF_SRC_PERF_INTERNAL_H
#define TOOLS_BENCH_PERF_SRC_PERF_INTERNAL_H

#include <stdbool.h>

#include "lib/base/core/buf.h"
#include "tools/e2e/case/case.h"
#include "tools/e2e/app/e2e_app.h"

bool perf_request_build(parity_new_runner *runner, const case_call *call, core_buf_t *out);

#endif
