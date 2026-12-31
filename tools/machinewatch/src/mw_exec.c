#include "tools/machinewatch/src/mw_internal.h"

#include <stdio.h>
#include <string.h>

enum { MAX_ARGV = MW_MAX_WORDS + 1 };

static char *argv_buf[MAX_ARGV];

static uint64_t ms_from_seconds(double timeout_s) {
    if (timeout_s <= 0.0) return 0u;
    double scaled = timeout_s * 1000.0;
    if (scaled >= (double)UINT64_MAX) return UINT64_MAX;
    return (uint64_t)scaled;
}

childrun_result mw_run_cmd(const mw_row *row, const mw_cmd_opt *opt, char *out) {
    uint32_t count = row->arg_count > opt->skip ? row->arg_count - opt->skip : 0u;
    for (uint32_t idx = 0; idx < count && idx + 1u < MAX_ARGV; idx++) {
        argv_buf[idx] = (char *)(uintptr_t)row->args[opt->skip + idx].ptr;
    }
    argv_buf[count] = NULL;
    childrun_spec spec = {argv_buf, out, MW_LOOK_ROOM, ms_from_seconds(opt->timeout_s), false, true, opt->err_tail, NULL, NULL};
    childrun_result res = childrun_run(&spec);
    if (res.timed_out) {
        (void)snprintf(out, MW_LOOK_ROOM, "no answer within %.15g seconds", opt->timeout_s);
        res.len = strlen(out);
        res.code = -1;
    }
    return res;
}
