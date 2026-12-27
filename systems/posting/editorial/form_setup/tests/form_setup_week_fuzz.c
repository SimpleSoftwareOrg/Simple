#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/posting/editorial/form_setup/tests/form_setup_bench.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static char form_setup_week_fuzz_args[4097];

static void form_setup_week_fuzz_require(bool holds) {
    if (!holds) abort();
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t copy = size > 4096u ? 4096u : size;
    evtest_rc result;
    form_setup_week_fuzz_require(form_setup_bench_open());
    if (size > 0u && (data[0] & 1u) != 0u) {
        rules_zone_set zone = {.std_offset_s = 0, .dst_offset_s = 0};
        form_setup_week_fuzz_require(rules_apply_zone(form_setup_bench_rules(), &zone) == RULES_OK);
        form_setup_bench_rules()->week_batch[data[0] % 16u] = data[0] & 2u;
    }
    memcpy(form_setup_week_fuzz_args, data, copy);
    form_setup_week_fuzz_args[copy] = '\0';
    result = form_setup_bench_call_as((uint8_t)(1u + (size > 1u ? data[1] % 3u : 0u)),
                                      form_setup_week_fuzz_args,
                                      (uint32_t)(size > 2u ? data[2] % 4u : 1u),
                                      (uint16_t)(size > 3u ? data[3] % 20u : 18u));
    form_setup_week_fuzz_require(result == EVTEST_OK || result == EVTEST_REFUSED);
    form_setup_week_fuzz_require(form_setup_bench_count(EDITORIAL_CALL_REPLY) <= 1u);
    form_setup_week_fuzz_require(form_setup_bench_count(EDITORIAL_SETUP_AUDITED) <= 1u);
    form_setup_week_fuzz_require(form_setup_bench_count(EDITORIAL_RULE_WEEK_BATCH_SET) <= 1u);
    form_setup_week_fuzz_require(form_setup_bench_count(EDITORIAL_ROUTE_STORY_SET) <= 1u);
    return 0;
}
