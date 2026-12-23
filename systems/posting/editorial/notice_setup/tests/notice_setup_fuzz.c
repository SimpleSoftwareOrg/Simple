#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#include "systems/posting/editorial/notice_setup/tests/notice_setup_bench.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static notice_setup_bench fuzz_bench;
static char fuzz_args[SETUP_BENCH_ARGS + 1];
static bool fuzz_opened;

static void require(bool holds) {
    if (!holds) abort();
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static const char head[] = "{\"kind\":\"notices\",";
    size_t start = size > 0u && (data[0] & 1u) != 0u ? sizeof head - 1u : 0u;
    size_t copy = size < SETUP_BENCH_ARGS - start ? size : SETUP_BENCH_ARGS - start;
    memset(fuzz_args, 0, sizeof fuzz_args);
    memcpy(fuzz_args, head, start);
    memcpy(fuzz_args + start, data, copy);
    if (!fuzz_opened) setup_bench_open(&fuzz_bench);
    fuzz_opened = true;
    setup_bench_ask(&fuzz_bench, fuzz_args, 1u);
    require(fuzz_bench.replies <= 1u && fuzz_bench.audits == fuzz_bench.replies);
    require(fuzz_bench.sets == 0u || (fuzz_bench.set.enabled == 0u && fuzz_bench.set.chat_id == 0));
    require(fuzz_bench.sets == 0u || notices_times_valid(&fuzz_bench.set));
    return 0;
}
