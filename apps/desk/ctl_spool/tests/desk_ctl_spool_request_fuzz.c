#include <stddef.h>
#include <stdint.h>

#include "apps/desk/ctl_spool/desk_ctl_spool.h"

static desk_ctl_clear_req desk_ctl_spool_fuzz_req;
static desk_ctl_parse_err desk_ctl_spool_fuzz_err;
static char desk_ctl_spool_fuzz_out[256];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_str_t text = {(const char *)data, size};
    core_buf_t out_buf;
    if (desk_ctl_parse_request(text, &desk_ctl_spool_fuzz_req, &desk_ctl_spool_fuzz_err)) {
        if (core_buf_init(&out_buf, desk_ctl_spool_fuzz_out, sizeof desk_ctl_spool_fuzz_out)) {
            (void)desk_ctl_format_request(&desk_ctl_spool_fuzz_req, &out_buf);
            (void)desk_ctl_format_clear_req(&desk_ctl_spool_fuzz_req, &out_buf);
        }
    }
    (void)desk_ctl_parse_clear_req(text, &desk_ctl_spool_fuzz_req, &desk_ctl_spool_fuzz_err);
    return 0;
}
