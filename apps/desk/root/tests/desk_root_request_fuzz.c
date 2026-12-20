#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/desk/ctl/desk_ctl.h"

static desk_ctl_clear_req desk_req_fuzz_req;
static desk_ctl_parse_err desk_req_fuzz_err;
static char desk_req_fuzz_out[256];
static char desk_req_fuzz_st[DESK_CTL_STATUS_BUF_MAX];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_str_t text = {(const char *)data, size};
    core_buf_t out_buf;
    core_buf_t st_buf;
    if (desk_ctl_parse_clear_req(text, &desk_req_fuzz_req, &desk_req_fuzz_err)) {
        if (core_buf_init(&out_buf, desk_req_fuzz_out, sizeof desk_req_fuzz_out)) {
            (void)desk_ctl_format_clear_req(&desk_req_fuzz_req, &out_buf);
        }
    }
    if (core_buf_init(&st_buf, desk_req_fuzz_st, sizeof desk_req_fuzz_st)) {
        (void)desk_ctl_eval_status_text(text, 1800000000, 10u, &st_buf);
    }
    return 0;
}
