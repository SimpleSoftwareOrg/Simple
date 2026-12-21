#include <stddef.h>
#include <stdint.h>

#include "apps/desk/ctl_status/desk_ctl_status.h"

static char desk_ctl_status_read_fuzz_out[512];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_buf_t out;
    if (!core_buf_init(&out, desk_ctl_status_read_fuzz_out, sizeof desk_ctl_status_read_fuzz_out)) return 0;
    (void)desk_ctl_eval_status_text((core_str_t){(const char *)data, size}, 1800000000, 10u, &out);
    return 0;
}
