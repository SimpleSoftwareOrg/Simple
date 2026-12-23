#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/posting/editorial/form_setup/tests/form_setup_bench.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static char form_setup_fuzz_args[4097];

static void form_setup_fuzz_require(bool holds) {
    if (!holds) abort();
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t copy = size > 4096u ? 4096u : size;
    editorial_channel_desc desc = {.image_min = 1u, .image_max = 2u, .text_max_chars = 4096u};
    evtest_rc result;
    form_setup_fuzz_require(form_setup_bench_open());
    form_setup_bench_route(1u, 1u, "bg");
    if (size > 0u && (data[0] & 1u) != 0u) form_setup_bench_channel(1u, &desc);
    memcpy(form_setup_fuzz_args, data, copy);
    form_setup_fuzz_args[copy] = '\0';
    result = form_setup_bench_submit(form_setup_fuzz_args);
    form_setup_fuzz_require(result == EVTEST_OK || result == EVTEST_REFUSED);
    form_setup_fuzz_require(form_setup_bench_count(EDITORIAL_CALL_REPLY) <= 1u);
    form_setup_fuzz_require(form_setup_bench_count(EDITORIAL_SETUP_AUDITED) <= 1u);
    form_setup_fuzz_require(form_setup_bench_count(EDITORIAL_ROUTE_FORM_SET) <= 1u);
    form_setup_fuzz_require(form_setup_bench_count(EDITORIAL_IMAGE_FORM_SET) <= 1u);
    return 0;
}
