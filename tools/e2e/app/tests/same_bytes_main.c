#include <stdio.h>

#include "tools/e2e/app/tests/samebytes.h"

static char out_buf[SAMEBYTES_OUT_BYTES];

int main(void) {
    core_buf_t out;
    if (!core_buf_init(&out, out_buf, sizeof out_buf)) return 1;
    if (!samebytes_run(&out)) return 1;
    if (fwrite(out.data, 1, out.len, stdout) != out.len) return 1;
    return fflush(stdout) == 0 ? 0 : 1;
}
